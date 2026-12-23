// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Chat/DAChatSubsystem.h"

#include "Chat/DAChatComponent.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Guilds/DAGuildComponent.h"
#include "HAL/PlatformTime.h"
#include "Market/DAMarketComponent.h"
#include "Misc/DateTime.h"
#include "Persistence/DAChatPersistence.h"
#include "Persistence/DAPersistenceSubsystem.h"

UDAChatSubsystem* UDAChatSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAChatSubsystem>() : nullptr;
}

bool UDAChatSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDAChatSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Router.Rules.MaxMessageLength = FMath::Clamp(MaxMessageLength, 1, 1000);
	Router.Rules.MaxRawLength = FMath::Max(Router.Rules.MaxMessageLength * 4, 256);
	Router.Rules.NearbyRadius = FMath::Max(0.f, NearbyRadius);
	Router.Rules.BurstSize = FMath::Max(1.f, BurstSize);
	Router.Rules.RefillPerSecond = FMath::Max(0.f, RefillPerSecond);
	Router.Rules.RepeatWindowSeconds = FMath::Max(0.f, RepeatWindowSeconds);
	Router.Rules.MaxIgnored = FMath::Max(0, MaxIgnored);
}

void UDAChatSubsystem::Deinitialize()
{
	FGameModeEvents::GameModePostLoginEvent.Remove(PostLoginHandle);
	PostLoginHandle.Reset();
	Super::Deinitialize();
}

void UDAChatSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!IsServerWorld())
	{
		return;
	}

	// A player who logs in gets their saved ignore list back in their chat box straight away.
	PostLoginHandle = FGameModeEvents::GameModePostLoginEvent.AddUObject(this, &UDAChatSubsystem::HandlePostLogin);

	// Ignore lists are saved with the world checkpoint. The section is registered even if saving is off, so a server
	// that turns saving on later finds nothing missing.
	if (UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(this))
	{
		TWeakObjectPtr<UDAChatSubsystem> WeakThis(this);
		Persistence->RegisterWorldSection(DAChatPersistence::SectionId, DAChatPersistence::SectionVersion,
			[WeakThis](TArray<uint8>& OutData)
			{
				const UDAChatSubsystem* Self = WeakThis.Get();
				if (!Self)
				{
					return false;
				}
				DAChatPersistence::Write(Self->Router.GetAllIgnored(), OutData);
				return true;
			},
			[WeakThis](uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
			{
				UDAChatSubsystem* Self = WeakThis.Get();
				return Self && Self->ImportSaved(SavedVersion, Data, OutError);
			});
	}
}

bool UDAChatSubsystem::ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> Loaded;
	if (!DAChatPersistence::Read(SavedVersion, Data, Loaded, OutError))
	{
		return false;
	}
	Router.ReplaceAllIgnored(Loaded);
	UE_LOG(LogDAGameplay, Log, TEXT("Chat: restored %d ignore lists from the save"), Router.GetAllIgnored().Num());
	// A host may already be in the world when the save loads.
	RefreshAllIgnoreViews();
	return true;
}

void UDAChatSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer)
{
	if (!GameMode || GameMode->GetWorld() != GetWorld() || !NewPlayer || !IsServerWorld())
	{
		return;
	}
	RefreshIgnoreView(NewPlayer->GetPlayerState<ADAPlayerState>());
}

void UDAChatSubsystem::RefreshAllIgnoreViews()
{
	TArray<ADAPlayerState*> States;
	GatherOnline(States);
	for (ADAPlayerState* State : States)
	{
		RefreshIgnoreView(State);
	}
}

bool UDAChatSubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

double UDAChatSubsystem::Now() const
{
	return FPlatformTime::Seconds();
}

FDAChatParticipant UDAChatSubsystem::MakeParticipant(const ADAPlayerState& State) const
{
	FDAChatParticipant Out;
	Out.Key = FDAPlayerKey::FromPlayerState(&State);
	Out.DisplayName = State.GetPlayerName();
	if (const APawn* Pawn = State.GetPawn(); IsValid(Pawn))
	{
		Out.bHasLocation = true;
		Out.Location = Pawn->GetActorLocation();
	}
	if (RegionResolver)
	{
		Out.RegionId = RegionResolver(State);
	}
	else if (const UDAMarketComponent* Market = State.GetMarketComponent())
	{
		Out.RegionId = Market->GetCurrentRegion();
	}
	if (const UDAGuildComponent* Guild = State.GetGuildComponent())
	{
		Out.GuildId = Guild->GetGuildId();
	}
	Out.PartyId = PartyResolver ? PartyResolver(Out.Key) : 0;
	return Out;
}

TArray<FDAChatParticipant> UDAChatSubsystem::GatherOnline(TArray<ADAPlayerState*>& OutStates) const
{
	TArray<FDAChatParticipant> Online;
	OutStates.Reset();
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return Online;
	}
	for (APlayerState* Base : GameState->PlayerArray)
	{
		ADAPlayerState* State = Cast<ADAPlayerState>(Base);
		// Inactive player states belong to players who dropped and may come back; they can't receive anything.
		if (!IsValid(State) || State->IsInactive() || !State->GetChatComponent())
		{
			continue;
		}
		Online.Add(MakeParticipant(*State));
		OutStates.Add(State);
	}
	return Online;
}

void UDAChatSubsystem::HandleSend(ADAPlayerState* Sender, EDAChatChannel Channel, const FString& Text, const FString& WhisperTarget)
{
	UDAChatComponent* SenderChat = Sender ? Sender->GetChatComponent() : nullptr;
	if (!SenderChat || !IsServerWorld())
	{
		return;
	}

	const double Clock = Now();
	if (Clock - LastPruneTime > 60.0)
	{
		LastPruneTime = Clock;
		Router.PruneIdle(Clock);
	}

	TArray<ADAPlayerState*> States;
	const TArray<FDAChatParticipant> Online = GatherOnline(States);
	// The sender's record comes from the server's own state, never from the request.
	const int32 SenderIndex = States.Find(Sender);
	const FDAChatParticipant SenderInfo = SenderIndex != INDEX_NONE ? Online[SenderIndex] : MakeParticipant(*Sender);

	const FDAChatOutcome Outcome = Router.Route(SenderInfo, Channel, Text, WhisperTarget, Online, Clock, FDateTime::UtcNow().ToUnixTimestamp());
	if (Outcome.Result != EDAChatResult::Ok)
	{
		SenderChat->SendResultToOwner(Channel, Outcome.Result);
		return;
	}

	for (int32 Index = 0; Index < Online.Num(); ++Index)
	{
		if (Outcome.Recipients.Contains(Online[Index].Key))
		{
			States[Index]->GetChatComponent()->DeliverToOwner(Outcome.Message);
		}
	}
	if (Outcome.bHasEcho)
	{
		SenderChat->DeliverToOwner(Outcome.Echo);
	}
	UE_LOG(LogDAGameplay, Verbose, TEXT("Chat: %s sent a line on channel %d to %d players"), *SenderInfo.Key.ToString(), static_cast<int32>(Channel),
		Outcome.Recipients.Num());
	OnChatRoutedNative.Broadcast(SenderInfo.Key, Outcome.Message, Outcome.Recipients.Num());
}

void UDAChatSubsystem::HandleIgnore(ADAPlayerState* Owner, const FString& PlayerName, bool bIgnore)
{
	UDAChatComponent* OwnerChat = Owner ? Owner->GetChatComponent() : nullptr;
	if (!OwnerChat || !IsServerWorld())
	{
		return;
	}
	const FDAPlayerKey OwnerKey = FDAPlayerKey::FromPlayerState(Owner);

	// Ignore requests share the chat rate limit, so they can't be used to flood the server either.
	if (!Router.TryConsumeToken(OwnerKey, Now()))
	{
		OwnerChat->SendResultToOwner(EDAChatChannel::System, EDAChatResult::RateLimited);
		return;
	}

	FString Name;
	if (!FDAChatRouter::CleanName(PlayerName, Router.Rules, Name))
	{
		OwnerChat->SendResultToOwner(EDAChatChannel::System, bIgnore ? EDAChatResult::NoTarget : EDAChatResult::NotIgnored);
		return;
	}

	EDAChatResult Result = EDAChatResult::NoTarget;
	if (bIgnore)
	{
		TArray<ADAPlayerState*> States;
		const TArray<FDAChatParticipant> Online = GatherOnline(States);
		if (const FDAChatParticipant* Target = FDAChatRouter::FindByName(Online, Name))
		{
			Result = Router.AddIgnore(OwnerKey, Target->Key, Target->DisplayName);
		}
	}
	else
	{
		Result = Router.RemoveIgnoreByName(OwnerKey, Name);
	}

	if (Result == EDAChatResult::Ok || Result == EDAChatResult::AlreadyIgnored)
	{
		RefreshIgnoreView(Owner);
	}
	if (Result != EDAChatResult::Ok)
	{
		OwnerChat->SendResultToOwner(EDAChatChannel::System, Result);
	}
}

void UDAChatSubsystem::RefreshIgnoreView(ADAPlayerState* Owner)
{
	UDAChatComponent* OwnerChat = Owner ? Owner->GetChatComponent() : nullptr;
	if (!OwnerChat)
	{
		return;
	}
	TArray<FString> Names;
	for (const FDAChatIgnoreEntry& Entry : Router.GetIgnored(FDAPlayerKey::FromPlayerState(Owner)))
	{
		Names.Add(Entry.Name);
	}
	OwnerChat->SetIgnoredNames(Names);
}

void UDAChatSubsystem::SendSystemMessage(ADAPlayerState* To, const FString& Text)
{
	if (!IsServerWorld())
	{
		return;
	}
	FString Clean;
	FDAChatRules SystemRules = Router.Rules;
	SystemRules.MaxMessageLength = FMath::Max(SystemRules.MaxMessageLength, 1000);
	SystemRules.MaxRawLength = FMath::Max(SystemRules.MaxRawLength, 4000);
	if (FDAChatRouter::CleanText(Text, SystemRules, Clean) != EDAChatResult::Ok)
	{
		return;
	}
	const FDAChatMessage Message = FDAChatRouter::MakeSystemMessage(Clean, FDateTime::UtcNow().ToUnixTimestamp());
	if (To)
	{
		if (UDAChatComponent* Chat = To->GetChatComponent())
		{
			Chat->DeliverToOwner(Message);
		}
		return;
	}
	TArray<ADAPlayerState*> States;
	GatherOnline(States);
	for (ADAPlayerState* State : States)
	{
		State->GetChatComponent()->DeliverToOwner(Message);
	}
}

void UDAChatSubsystem::MutePlayer(const FDAPlayerKey& Player, float Seconds)
{
	if (Seconds <= 0.f)
	{
		Router.Unmute(Player);
		return;
	}
	Router.Mute(Player, Now() + Seconds);
}

bool UDAChatSubsystem::IsPlayerMuted(const FDAPlayerKey& Player) const
{
	return Router.IsMuted(Player, Now());
}
