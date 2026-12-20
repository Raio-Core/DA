// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Parties/DAPartySubsystem.h"
#include "AbilitySystemComponent.h"
#include "Chat/DAChatSubsystem.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Parties/DAPartyComponent.h"
#include "TimerManager.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DAPartySubsystemPrivate
{
	/** The name infamy files the party association under, so it sits beside the guild one instead of replacing it. */
	const FName InfamyAssociationSource(TEXT("Parties"));

	const TCHAR* EventName(EDAPartyEventType Type)
	{
		switch (Type)
		{
		case EDAPartyEventType::InviteSent: return TEXT("invited");
		case EDAPartyEventType::InviteDeclined: return TEXT("declined");
		case EDAPartyEventType::InviteExpired: return TEXT("invite expired");
		case EDAPartyEventType::Formed: return TEXT("formed");
		case EDAPartyEventType::Joined: return TEXT("joined");
		case EDAPartyEventType::Left: return TEXT("left");
		case EDAPartyEventType::Kicked: return TEXT("kicked");
		case EDAPartyEventType::RemovedOffline: return TEXT("removed (offline)");
		case EDAPartyEventType::LeaderChanged: return TEXT("now leads");
		case EDAPartyEventType::Disbanded: return TEXT("disbanded");
		default: return TEXT("?");
		}
	}
}

UDAPartySubsystem* UDAPartySubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAPartySubsystem>() : nullptr;
}

bool UDAPartySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDAPartySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UDAZoneRiskSubsystem>();
	Collection.InitializeDependency<UDAInfamySubsystem>();
	Super::Initialize(Collection);

	if (!RulesAsset.IsNull())
	{
		if (const UDAPartyRulesAsset* Loaded = RulesAsset.LoadSynchronous())
		{
			Rules = Loaded->Rules;
		}
		else
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Parties: rules %s did not load; using built-in rules"), *RulesAsset.ToString());
		}
	}
	FString Error;
	if (!Rules.Validate(Error))
	{
		UE_LOG(LogDAGameplay, Error, TEXT("Parties: rules are invalid (%s); using built-in rules"), *Error);
		Rules = FDAPartyRules();
	}
}

bool UDAPartySubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

double UDAPartySubsystem::GetNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	// Server world time, which clients also know, so invite expiry can be shown as a countdown.
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

void UDAPartySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!IsServerWorld())
	{
		return;
	}

	if (bInstallInfamyHooks)
	{
		if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
		{
			TWeakObjectPtr<UDAPartySubsystem> WeakThis(this);
			Infamy->SetExtraAssociationProvider(DAPartySubsystemPrivate::InfamyAssociationSource, [WeakThis](const FDAPlayerKey& A, const FDAPlayerKey& B)
			{
				const UDAPartySubsystem* Self = WeakThis.Get();
				return Self && Self->Roster.AreAssociated(A, B, Self->GetNow());
			});
		}
		else
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Parties: no infamy subsystem, so partymates are not known to infamy"));
		}
	}

	// Party chat: the chat subsystem asks which party a speaker is in; until this is set, /p is refused.
	if (UDAChatSubsystem* Chat = InWorld.GetSubsystem<UDAChatSubsystem>())
	{
		TWeakObjectPtr<UDAPartySubsystem> WeakThis(this);
		Chat->SetPartyResolver([WeakThis](const FDAPlayerKey& Player) -> int64
		{
			const UDAPartySubsystem* Self = WeakThis.Get();
			return Self ? Self->GetPartyIdValue(Player) : 0;
		});
	}

	InWorld.GetTimerManager().SetTimer(TickHandle, this, &UDAPartySubsystem::TickParties, FMath::Max(0.25f, TickIntervalSeconds), true);
	UE_LOG(LogDAGameplay, Log, TEXT("Parties: active (up to %d members)"), Rules.MaxMembers);
}

void UDAPartySubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickHandle);
		if (UDAInfamySubsystem* Infamy = World->GetSubsystem<UDAInfamySubsystem>())
		{
			Infamy->SetExtraAssociationProvider(DAPartySubsystemPrivate::InfamyAssociationSource, nullptr);
		}
		if (UDAChatSubsystem* Chat = World->GetSubsystem<UDAChatSubsystem>())
		{
			Chat->SetPartyResolver(nullptr);
		}
	}
	OnPartyEventNative.Clear();
	Super::Deinitialize();
}

// ---- Reads ----

FDAPlayerKey UDAPartySubsystem::KeyOf(const APlayerState* PlayerState)
{
	return FDAPlayerKey::FromPlayerState(PlayerState);
}

bool UDAPartySubsystem::IsAlive(const ADAPlayerState* PlayerState)
{
	const APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
	if (!IsValid(Pawn))
	{
		return false;
	}
	const UAbilitySystemComponent* ASC = PlayerState->GetAbilitySystemComponent();
	return ASC && !ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead);
}

bool UDAPartySubsystem::AreInSameParty(const APlayerState* A, const APlayerState* B) const
{
	return A && B && Roster.AreInSameParty(KeyOf(A), KeyOf(B));
}

bool UDAPartySubsystem::IsDamageBlocked(AActor* SourceActor, AActor* TargetActor) const
{
	if (!IsServerWorld() || !TargetActor || Roster.Parties.Num() == 0)
	{
		return false;
	}
	const ADAPlayerState* Attacker = UDAZoneRiskSubsystem::ResolvePlayerState(SourceActor);
	const ADAPlayerState* Defender = UDAZoneRiskSubsystem::ResolvePlayerState(TargetActor);
	if (!Attacker || !Defender || Attacker == Defender)
	{
		return false;
	}
	// The target's body decides the zone (the attacker may be shooting across a border). A player state has no
	// location of its own, so use its pawn.
	const APawn* DefenderBody = Defender->GetPawn();
	const FVector Where = DefenderBody ? DefenderBody->GetActorLocation() : TargetActor->GetActorLocation();
	const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this);
	const EDAZoneRiskTier Tier = Zones ? Zones->GetTierAt(Where) : EDAZoneRiskTier::Safe;
	return Roster.ShouldBlockDamage(KeyOf(Attacker), KeyOf(Defender), Tier, Rules);
}

bool UDAPartySubsystem::SharesLootWindow(const APlayerState* Killer, const APlayerState* Looter) const
{
	return Killer && Looter && Roster.SharesLootWindow(KeyOf(Killer), KeyOf(Looter), Rules);
}

void UDAPartySubsystem::AddSharedKillCredit(TArray<TWeakObjectPtr<ADAPlayerState>>& Participants, const FVector& Location) const
{
	if (!IsServerWorld() || Roster.Parties.Num() == 0 || !(Rules.KillCreditRange > 0.f))
	{
		return;
	}
	TArray<FDAPlayerKey> Keys;
	for (const TWeakObjectPtr<ADAPlayerState>& Participant : Participants)
	{
		if (const ADAPlayerState* PlayerState = Participant.Get())
		{
			Keys.Add(KeyOf(PlayerState));
		}
	}
	const TMap<FDAPlayerKey, ADAPlayerState*> Online = GatherOnlinePlayers();
	const double RangeSquared = FMath::Square(static_cast<double>(Rules.KillCreditRange));
	auto IsEligible = [&Online, &Location, RangeSquared](const FDAPlayerKey& Player)
	{
		ADAPlayerState* const* Found = Online.Find(Player);
		if (!Found || !IsAlive(*Found))
		{
			return false;
		}
		const APawn* Body = (*Found)->GetPawn();
		return Body && FVector::DistSquared(Body->GetActorLocation(), Location) <= RangeSquared;
	};
	for (const FDAPlayerKey& Extra : Roster.GetSharedCredit(Keys, IsEligible, Rules))
	{
		if (ADAPlayerState* const* Found = Online.Find(Extra))
		{
			Participants.Add(*Found);
		}
	}
}

// ---- Chat hook ----

FName UDAPartySubsystem::MakeChannelName(const FDAPartyId& Party)
{
	return Party.IsValid() ? FName(*FString::Printf(TEXT("Party.%lld"), Party.Value)) : NAME_None;
}

int64 UDAPartySubsystem::GetPartyIdValue(const FDAPlayerKey& Player) const
{
	return Roster.GetPartyOf(Player).Value;
}

FDAPartyId UDAPartySubsystem::GetPartyIdOf(const APlayerState* Player) const
{
	return Player ? Roster.GetPartyOf(KeyOf(Player)) : FDAPartyId();
}

TArray<ADAPlayerState*> UDAPartySubsystem::GetChatRecipients(const APlayerState* Sender) const
{
	TArray<ADAPlayerState*> Recipients;
	const FDAParty* Party = Sender ? Roster.FindPartyOf(KeyOf(Sender)) : nullptr;
	if (!Party)
	{
		return Recipients;
	}
	const TMap<FDAPlayerKey, ADAPlayerState*> Online = GatherOnlinePlayers();
	for (const FDAPartyMember& Member : Party->Members)
	{
		if (ADAPlayerState* const* Found = Online.Find(Member.Player))
		{
			Recipients.Add(*Found);
		}
	}
	return Recipients;
}

// ---- Requests ----

EDAPartyResult UDAPartySubsystem::Invite(ADAPlayerState* Actor, ADAPlayerState* Target)
{
	if (!IsServerWorld() || !Actor)
	{
		return EDAPartyResult::ServerError;
	}
	if (!IsValid(Target) || Target->IsInactive())
	{
		return EDAPartyResult::InvalidPlayer;
	}
	const EDAPartyResult Result = Roster.Invite(KeyOf(Actor), KeyOf(Target), GetNow(), Rules);
	Publish();
	return Result;
}

EDAPartyResult UDAPartySubsystem::RespondToInvite(ADAPlayerState* Actor, const FDAPlayerKey& Inviter, bool bAccept)
{
	if (!IsServerWorld() || !Actor)
	{
		return EDAPartyResult::ServerError;
	}
	const FDAPlayerKey Self = KeyOf(Actor);
	const EDAPartyResult Result = bAccept ? Roster.AcceptInvite(Self, Inviter, GetNow(), Rules) : Roster.DeclineInvite(Self, Inviter);
	Publish();
	return Result;
}

EDAPartyResult UDAPartySubsystem::Leave(ADAPlayerState* Actor)
{
	if (!IsServerWorld() || !Actor)
	{
		return EDAPartyResult::ServerError;
	}
	const EDAPartyResult Result = Roster.Leave(KeyOf(Actor), GetNow(), Rules);
	Publish();
	return Result;
}

EDAPartyResult UDAPartySubsystem::Kick(ADAPlayerState* Actor, const FDAPlayerKey& Target)
{
	if (!IsServerWorld() || !Actor)
	{
		return EDAPartyResult::ServerError;
	}
	const EDAPartyResult Result = Roster.Kick(KeyOf(Actor), Target, GetNow(), Rules);
	Publish();
	return Result;
}

EDAPartyResult UDAPartySubsystem::TransferLeadership(ADAPlayerState* Actor, const FDAPlayerKey& Target)
{
	if (!IsServerWorld() || !Actor)
	{
		return EDAPartyResult::ServerError;
	}
	const EDAPartyResult Result = Roster.TransferLeadership(KeyOf(Actor), Target);
	Publish();
	return Result;
}

EDAPartyResult UDAPartySubsystem::Disband(ADAPlayerState* Actor)
{
	if (!IsServerWorld() || !Actor)
	{
		return EDAPartyResult::ServerError;
	}
	const EDAPartyResult Result = Roster.Disband(KeyOf(Actor), GetNow(), Rules);
	Publish();
	return Result;
}

// ---- Clock and views ----

void UDAPartySubsystem::TickParties()
{
	const double Now = GetNow();
	const TMap<FDAPlayerKey, ADAPlayerState*> Online = GatherOnlinePlayers();
	TSet<FDAPlayerKey> OnlineKeys;
	for (const auto& Pair : Online)
	{
		OnlineKeys.Add(Pair.Key);
	}
	Roster.Expire(Now);
	Roster.UpdatePresence(OnlineKeys, Now, Rules);
	Publish();
}

void UDAPartySubsystem::Publish()
{
	const TArray<FDAPartyEvent> Events = Roster.TakeEvents();
	for (const FDAPartyEvent& Event : Events)
	{
		UE_LOG(LogDAGameplay, Log, TEXT("Party %s: %s %s %s"), *Event.Party.ToString(), *Event.Player.ToString(),
			DAPartySubsystemPrivate::EventName(Event.Type), *Event.Other.ToString());
		OnPartyEventNative.Broadcast(Event);
	}
	// Online state changes (a member going offline) show in views too, so refresh every tick, not only on events.
	// SetServerState skips unchanged views, so an idle refresh costs no bandwidth.
	RefreshViews(GatherOnlinePlayers());
}

void UDAPartySubsystem::RefreshViews(const TMap<FDAPlayerKey, ADAPlayerState*>& Online)
{
	const double Now = GetNow();
	for (const auto& Pair : Online)
	{
		UDAPartyComponent* Component = Pair.Value->GetPartyComponent();
		if (!Component)
		{
			continue;
		}
		TArray<FDAPartyMemberView> MemberViews;
		const FDAParty* Party = Roster.FindPartyOf(Pair.Key);
		if (Party)
		{
			MemberViews.Reserve(Party->Members.Num());
			for (const FDAPartyMember& Member : Party->Members)
			{
				FDAPartyMemberView& View = MemberViews.AddDefaulted_GetRef();
				View.PlayerKey = Member.Player.ToString();
				const FString* Name = LastKnownNames.Find(Member.Player);
				View.DisplayName = Name ? *Name : FString();
				View.bLeader = Party->Leader == Member.Player;
				View.bOnline = Online.Contains(Member.Player);
			}
		}
		TArray<FDAPartyInviteView> InviteViews;
		for (const FDAPartyInvite& Invite : Roster.GetInvitesFor(Pair.Key, Now))
		{
			FDAPartyInviteView& View = InviteViews.AddDefaulted_GetRef();
			View.InviterKey = Invite.Inviter.ToString();
			const FString* Name = LastKnownNames.Find(Invite.Inviter);
			View.InviterName = Name ? *Name : FString();
			View.ExpiresAtServerTime = Invite.ExpiresAt;
		}
		Component->SetServerState(Party ? Party->Id : FDAPartyId(), Party && Party->Leader == Pair.Key, MemberViews, InviteViews);
	}
}

TMap<FDAPlayerKey, ADAPlayerState*> UDAPartySubsystem::GatherOnlinePlayers() const
{
	TMap<FDAPlayerKey, ADAPlayerState*> Online;
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return Online;
	}
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		ADAPlayerState* DAPlayerState = Cast<ADAPlayerState>(PlayerState);
		if (!IsValid(DAPlayerState) || DAPlayerState->IsInactive())
		{
			continue;
		}
		const FDAPlayerKey Key = KeyOf(DAPlayerState);
		if (Key.IsValid())
		{
			Online.Add(Key, DAPlayerState);
			LastKnownNames.Add(Key, DAPlayerState->GetPlayerName());
		}
	}
	return Online;
}

#if !UE_BUILD_SHIPPING

void UDAPartySubsystem::DevDump() const
{
	UE_LOG(LogDAGameplay, Log, TEXT("Parties: %d parties, %d open invites, %d remembered pairs"), Roster.Parties.Num(), Roster.Invites.Num(),
		Roster.RecentlyGroupedUntil.Num());
	for (const auto& Pair : Roster.Parties)
	{
		FString Names;
		for (const FDAPartyMember& Member : Pair.Value.Members)
		{
			const FString* Name = LastKnownNames.Find(Member.Player);
			Names += FString::Printf(TEXT("%s%s%s "), Name ? **Name : *Member.Player.ToString(), Pair.Value.Leader == Member.Player ? TEXT("*") : TEXT(""),
				Member.IsOnline() ? TEXT("") : TEXT("(away)"));
		}
		UE_LOG(LogDAGameplay, Log, TEXT("  %s: %s"), *Pair.Key.ToString(), *Names);
	}
}

namespace DAPartySubsystemPrivate
{
	UDAPartySubsystem* ServerSubsystem(UWorld* World)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogDAGameplay, Warning, TEXT("Parties: run this on the server (dedicated server console or listen server)"));
			return nullptr;
		}
		return World->GetSubsystem<UDAPartySubsystem>();
	}

	ADAPlayerState* FindPlayerByName(UWorld* World, const FString& Name)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		if (!GameState)
		{
			return nullptr;
		}
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (PlayerState && PlayerState->GetPlayerName().Equals(Name, ESearchCase::IgnoreCase))
			{
				return Cast<ADAPlayerState>(PlayerState);
			}
		}
		return nullptr;
	}

	FAutoConsoleCommandWithWorld DumpCommand(TEXT("DA.Party.Dump"), TEXT("Logs every party on this server (* leads)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (const UDAPartySubsystem* Parties = ServerSubsystem(World))
			{
				Parties->DevDump();
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs InviteCommand(TEXT("DA.Party.Invite"),
		TEXT("DA.Party.Invite <InviterName> <TargetName>: dev only, sends an invite as if the inviter asked (all rules still apply)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UDAPartySubsystem* Parties = ServerSubsystem(World);
			if (!Parties || Args.Num() < 2)
			{
				return;
			}
			ADAPlayerState* Inviter = FindPlayerByName(World, Args[0]);
			ADAPlayerState* Target = FindPlayerByName(World, Args[1]);
			if (!Inviter || !Target)
			{
				UE_LOG(LogDAGameplay, Warning, TEXT("Parties: no player named %s"), Inviter ? *Args[1] : *Args[0]);
				return;
			}
			UE_LOG(LogDAGameplay, Log, TEXT("Parties: invite %s -> %s: %s"), *Args[0], *Args[1],
				*UEnum::GetValueAsString(Parties->Invite(Inviter, Target)));
		}));
}

#endif // !UE_BUILD_SHIPPING
