// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminSubsystem.h"

#include "DAAdmin.h"
#include "Chat/DAChatSubsystem.h"
#include "DAAdminComponent.h"
#include "DAAdminSaveTypes.h"
#include "JsonObjectConverter.h"
#include "DAAdminSettings.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "Infamy/DAInfamyTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Net/DataChannel.h"
#include "TimerManager.h"

UDAAdminSubsystem* UDAAdminSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAAdminSubsystem>() : nullptr;
}

bool UDAAdminSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UDAAdminSubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void UDAAdminSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PostLoginHandle = FGameModeEvents::GameModePostLoginEvent.AddUObject(this, &ThisClass::HandlePostLogin);
	PreLoginHandle = FGameModeEvents::GameModePreLoginEvent.AddUObject(this, &ThisClass::HandlePreLogin);
}

void UDAAdminSubsystem::Deinitialize()
{
	FGameModeEvents::GameModePostLoginEvent.Remove(PostLoginHandle);
	FGameModeEvents::GameModePreLoginEvent.Remove(PreLoginHandle);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(OverlayTimer);
	}
	SessionRoles.Reset();
	Super::Deinitialize();
}

void UDAAdminSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!IsServerWorld())
	{
		return;
	}
	const float OverlayInterval = FMath::Max(0.1f, GetDefault<UDAAdminSettings>()->OverlayInterval);
	InWorld.GetTimerManager().SetTimer(OverlayTimer, this, &ThisClass::PushOverlays, OverlayInterval, /*bLoop*/ true);

	// Players carried over by seamless travel never go through PostLogin.
	for (FConstPlayerControllerIterator It = InWorld.GetPlayerControllerIterator(); It; ++It)
	{
		EnsureAdminComponent(It->Get());
	}
}

void UDAAdminSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer)
{
	if (!GameMode || GameMode->GetWorld() != GetWorld() || !IsServerWorld())
	{
		return;
	}
	EnsureAdminComponent(NewPlayer);
}

void UDAAdminSubsystem::EnsureAdminComponent(APlayerController* PlayerController)
{
	if (!PlayerController)
	{
		return;
	}
	UDAAdminComponent* Admin = PlayerController->FindComponentByClass<UDAAdminComponent>();
	if (!Admin)
	{
		Admin = NewObject<UDAAdminComponent>(PlayerController, TEXT("DAAdmin"));
		Admin->RegisterComponent();
	}
	const EDAAdminRole NewRole = ResolveRole(PlayerController);
	Admin->SetRole(NewRole);
	// Chat keeps mutes in memory only; a muted player who rejoins (or a server restart) gets theirs back from the save.
	PushMuteToChat(GetPlayerId(PlayerController));
	if (NewRole > EDAAdminRole::None)
	{
		UE_LOG(LogDAAdmin, Log, TEXT("%s (%s) joined as %s"),
			*GetPlayerName(PlayerController), *GetPlayerId(PlayerController), *DAAdmin::RoleName(NewRole));
	}
}

FString UDAAdminSubsystem::GetPlayerId(const APlayerController* PlayerController)
{
	const APlayerState* PlayerState = PlayerController ? PlayerController->PlayerState.Get() : nullptr;
	if (PlayerState && PlayerState->GetUniqueId().IsValid())
	{
		return PlayerState->GetUniqueId().ToString();
	}
	return FString();
}

FString UDAAdminSubsystem::GetPlayerName(const APlayerController* PlayerController)
{
	const APlayerState* PlayerState = PlayerController ? PlayerController->PlayerState.Get() : nullptr;
	return PlayerState ? PlayerState->GetPlayerName() : FString(TEXT("server console"));
}

namespace
{
	/** Session roles fall back to the name when a player has no platform ID (some offline setups). */
	FString SessionKey(const APlayerController* PlayerController)
	{
		const FString Id = UDAAdminSubsystem::GetPlayerId(PlayerController);
		return Id.IsEmpty() ? TEXT("name:") + UDAAdminSubsystem::GetPlayerName(PlayerController) : Id;
	}

	EDAAdminRole HigherRole(EDAAdminRole A, EDAAdminRole B)
	{
		return A >= B ? A : B;
	}
}

EDAAdminRole UDAAdminSubsystem::ResolveRole(const APlayerController* PlayerController) const
{
	if (!PlayerController)
	{
		return EDAAdminRole::None;
	}

	const_cast<UDAAdminSubsystem*>(this)->LoadModeration(); // saved roles join SessionRoles on first use

	if (const EDAAdminRole* Session = SessionRoles.Find(SessionKey(PlayerController)))
	{
		return *Session; // can demote as well as promote
	}

	const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
	const FString Id = GetPlayerId(PlayerController);
	EDAAdminRole Best = EDAAdminRole::None;

	if (!Id.IsEmpty())
	{
		for (const FDAAdminGrant& Grant : Settings->Grants)
		{
			if (Grant.PlayerId == Id && Grant.Role > Best)
			{
				Best = Grant.Role;
			}
		}
	}

#if !UE_BUILD_SHIPPING
	const UWorld* World = GetWorld();
	if (World)
	{
		if (Settings->bDeveloperInPIE && World->IsPlayInEditor())
		{
			Best = HigherRole(Best, EDAAdminRole::Developer);
		}
		if (Settings->bDeveloperInStandalone && World->GetNetMode() == NM_Standalone)
		{
			Best = HigherRole(Best, EDAAdminRole::Developer);
		}
		if (Settings->bOwnerForListenHost && World->GetNetMode() == NM_ListenServer && PlayerController->IsLocalController())
		{
			Best = EDAAdminRole::Owner;
		}
	}
	Best = HigherRole(Best, Settings->DefaultRoleInDevelopment);
#endif

	return Best;
}

void UDAAdminSubsystem::SetSessionRole(APlayerController* PlayerController, EDAAdminRole NewRole, const FString& By)
{
	if (!PlayerController || !IsServerWorld())
	{
		return;
	}
	LoadModeration();
	SessionRoles.Add(SessionKey(PlayerController), NewRole);

	// Keep it across restarts when the player has a platform ID. Player (None) removes the saved grant, so standing
	// grants and the development rules apply again after a restart.
	const FString Id = GetPlayerId(PlayerController);
	if (!Id.IsEmpty() && Moderation.IsValid())
	{
		Moderation->Roles.RemoveAll([&Id](const FDAAdminSavedRole& R) { return R.PlayerId == Id; });
		if (NewRole != EDAAdminRole::None)
		{
			FDAAdminSavedRole& Saved = Moderation->Roles.AddDefaulted_GetRef();
			Saved.PlayerId = Id;
			Saved.Name = GetPlayerName(PlayerController);
			Saved.Role = NewRole;
			Saved.By = By;
			Saved.At = FDateTime::UtcNow().ToIso8601();
		}
		SaveModeration();
	}
	if (UDAAdminComponent* Admin = UDAAdminComponent::FindFor(PlayerController))
	{
		Admin->SetRole(NewRole);
	}
}

FDAAdminResult UDAAdminSubsystem::RunCommand(APlayerController* Caller, const FString& Line)
{
	if (!IsServerWorld())
	{
		return FDAAdminResult::Fail(TEXT("Admin commands only run on the server."));
	}

	FDAAdminContext Context;
	Context.World = GetWorld();
	Context.Caller = Caller;
	Context.CallerAdmin = Caller ? UDAAdminComponent::FindFor(Caller) : nullptr;
	Context.Role = Caller ? (Context.CallerAdmin ? Context.CallerAdmin->GetRole() : EDAAdminRole::None) : EDAAdminRole::Owner;

	const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
	const FDAAdminResult Result = FDAAdminRegistry::Get().Execute(Line, Context, Settings->CommandRules);
	WriteAudit(Caller, Context.Role, Line, Result);
	return Result;
}

void UDAAdminSubsystem::WriteAudit(APlayerController* Caller, EDAAdminRole Role, const FString& Line, const FDAAdminResult& Result) const
{
	const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
	if (Role == EDAAdminRole::None && !Settings->bAuditPlayerAttempts)
	{
		return;
	}

	const FString Entry = FString::Printf(TEXT("%s | %s | %s | %s | %s | %s | %s"),
		*FDateTime::UtcNow().ToIso8601(),
		*GetPlayerName(Caller),
		*GetPlayerId(Caller),
		*DAAdmin::RoleName(Role),
		*Line.Replace(TEXT("\n"), TEXT(" ")),
		Result.bOk ? TEXT("ok") : TEXT("refused"),
		*Result.Message.Replace(TEXT("\n"), TEXT(" / ")));

	UE_LOG(LogDAAdmin, Log, TEXT("%s"), *Entry);

	if (Settings->bWriteAuditLog)
	{
		const FString Path = FPaths::Combine(FPaths::ProjectLogDir(), TEXT("DAAdminAudit.log"));
		FFileHelper::SaveStringToFile(Entry + LINE_TERMINATOR, *Path,
			FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	}
}

void UDAAdminSubsystem::TrackSpawned(AActor* Actor)
{
	SpawnedActors.RemoveAll([](const TWeakObjectPtr<AActor>& Weak) { return !Weak.IsValid(); });
	if (Actor)
	{
		SpawnedActors.Add(Actor);
	}
}

int32 UDAAdminSubsystem::DestroySpawned()
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& Weak : SpawnedActors)
	{
		if (AActor* Actor = Weak.Get())
		{
			Actor->Destroy();
			++Count;
		}
	}
	SpawnedActors.Reset();
	return Count;
}

void UDAAdminSubsystem::KeepAlive(UObject* Object)
{
	if (Object)
	{
		KeptAlive.AddUnique(Object);
	}
}

AActor* UDAAdminSubsystem::GetSelected(const APlayerController* PlayerController) const
{
	const TWeakObjectPtr<AActor>* Found = Selected.Find(PlayerController);
	return Found ? Found->Get() : nullptr;
}

void UDAAdminSubsystem::SetSelected(const APlayerController* PlayerController, AActor* Actor)
{
	if (PlayerController)
	{
		Selected.Add(PlayerController, Actor);
	}
}

FString UDAAdminSubsystem::GetMapSaveDir() const
{
	const UWorld* World = GetWorld();
	// PIE prefixes the map name (UEDPIE_0_); strip it so PIE and packaged runs share files.
	const FString Map = World ? UWorld::RemovePIEPrefix(World->GetMapName()) : FString(TEXT("Unknown"));
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("DAAdmin"), Map);
}

// ---- Moderation ----

namespace
{
	bool IsLive(const FDAAdminSanction& S, const FDateTime& Now)
	{
		if (S.Until.IsEmpty())
		{
			return true; // permanent
		}
		FDateTime Until;
		return FDateTime::ParseIso8601(*S.Until, Until) && Until > Now;
	}

	bool Matches(const FDAAdminSanction& S, const FString& IdOrName)
	{
		return S.PlayerId == IdOrName || S.Name.Equals(IdOrName, ESearchCase::IgnoreCase);
	}

	FString UntilText(const FDAAdminSanction& S)
	{
		return S.Until.IsEmpty() ? FString(TEXT("permanent")) : TEXT("until ") + S.Until;
	}
}

void UDAAdminSubsystem::PushMuteToChat(const FString& PlayerId)
{
	UDAChatSubsystem* Chat = UDAChatSubsystem::Get(this);
	if (!Chat || PlayerId.IsEmpty())
	{
		return;
	}
	LoadModeration();
	// A permanent mute is ten years on chat's clock, which is far longer than any server stays up.
	constexpr float PermanentSeconds = 10.f * 365.f * 24.f * 3600.f;
	const FDateTime UtcNow = FDateTime::UtcNow();
	float Seconds = 0.f;
	for (const FDAAdminSanction& S : Moderation->Mutes)
	{
		if (S.PlayerId != PlayerId || !IsLive(S, UtcNow))
		{
			continue;
		}
		FDateTime MuteEnds;
		Seconds = (S.Until.IsEmpty() || !FDateTime::ParseIso8601(*S.Until, MuteEnds))
			? PermanentSeconds
			: static_cast<float>(FMath::Max(1.0, (MuteEnds - UtcNow).GetTotalSeconds()));
	}
	// Zero lifts any mute chat still holds for them.
	Chat->MutePlayer(FDAPlayerKey(PlayerId), Seconds);
}

FString UDAAdminSubsystem::ModerationPath() const
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("DAAdmin"), TEXT("Moderation.json"));
}

void UDAAdminSubsystem::LoadModeration()
{
	if (bModerationLoaded)
	{
		return;
	}
	bModerationLoaded = true;
	Moderation = MakeShared<FDAAdminModerationFile>();
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *ModerationPath()))
	{
		if (!FJsonObjectConverter::JsonObjectStringToUStruct(Text, Moderation.Get(), 0, 0))
		{
			UE_LOG(LogDAAdmin, Error, TEXT("%s could not be read; moderation starts empty and the file is left alone until the next change."), *ModerationPath());
		}
	}
	for (const FDAAdminSavedRole& Saved : Moderation->Roles)
	{
		if (!Saved.PlayerId.IsEmpty() && !SessionRoles.Contains(Saved.PlayerId))
		{
			SessionRoles.Add(Saved.PlayerId, Saved.Role);
		}
	}
	UE_LOG(LogDAAdmin, Log, TEXT("Moderation: %d saved roles, %d bans, %d mutes."), Moderation->Roles.Num(), Moderation->Bans.Num(), Moderation->Mutes.Num());
}

void UDAAdminSubsystem::SaveModeration() const
{
	if (!Moderation.IsValid())
	{
		return;
	}
	FString Text;
	if (FJsonObjectConverter::UStructToJsonObjectString(*Moderation, Text))
	{
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(ModerationPath()), /*Tree*/ true);
		FFileHelper::SaveStringToFile(Text, *ModerationPath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
}

bool UDAAdminSubsystem::RemovePlayer(APlayerController* PlayerController, const FString& Message)
{
	UWorld* World = PlayerController ? PlayerController->GetWorld() : nullptr;
	AGameModeBase* GameMode = World ? World->GetAuthGameMode() : nullptr;
	if (!GameMode || !GameMode->GameSession || PlayerController->IsLocalController())
	{
		return false;
	}
	// The same message a refused login gets: the client raises it as a network failure with this text, and the admin
	// UI shows it once the client is back on its own map.
	if (UNetConnection* Connection = PlayerController->GetNetConnection())
	{
		FString Text = Message;
		FNetControlMessage<NMT_Failure>::Send(Connection, Text);
		Connection->FlushNet(true);
	}
	return GameMode->GameSession->KickPlayer(PlayerController, FText::FromString(Message));
}

void UDAAdminSubsystem::HandlePreLogin(AGameModeBase* GameMode, const FUniqueNetIdRepl& NewPlayer, FString& ErrorMessage)
{
	if (!GameMode || GameMode->GetWorld() != GetWorld() || !ErrorMessage.IsEmpty() || !NewPlayer.IsValid())
	{
		return;
	}
	LoadModeration();
	const FString Id = NewPlayer.ToString();
	const FDateTime Now = FDateTime::UtcNow();
	for (const FDAAdminSanction& Ban : Moderation->Bans)
	{
		if (Ban.PlayerId == Id && IsLive(Ban, Now))
		{
			ErrorMessage = FString::Printf(TEXT("You are banned from this server (%s). Reason: %s"), *UntilText(Ban),
				Ban.Reason.IsEmpty() ? TEXT("none given") : *Ban.Reason);
			UE_LOG(LogDAAdmin, Log, TEXT("Refused banned player %s (%s)."), *Ban.Name, *Id);
			return;
		}
	}
}

static void AddSanction(TArray<FDAAdminSanction>& List, const FString& PlayerId, const FString& Name, const FString& Reason,
	const FString& By, FDateTime Until)
{
	List.RemoveAll([&PlayerId](const FDAAdminSanction& S) { return S.PlayerId == PlayerId; });
	FDAAdminSanction& S = List.AddDefaulted_GetRef();
	S.PlayerId = PlayerId;
	S.Name = Name;
	S.Reason = Reason;
	S.By = By;
	S.At = FDateTime::UtcNow().ToIso8601();
	S.Until = Until.GetTicks() == 0 ? FString() : Until.ToIso8601();
}

void UDAAdminSubsystem::Ban(const FString& PlayerId, const FString& Name, const FString& Reason, const FString& By, FDateTime Until)
{
	LoadModeration();
	AddSanction(Moderation->Bans, PlayerId, Name, Reason, By, Until);
	SaveModeration();

	UWorld* World = GetWorld();
	AGameModeBase* GameMode = World ? World->GetAuthGameMode() : nullptr;
	if (!GameMode || !GameMode->GameSession)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && GetPlayerId(PC) == PlayerId && !PC->IsLocalController())
		{
			RemovePlayer(PC, FString::Printf(TEXT("You are banned from this server (%s). Reason: %s"), *UntilText(Moderation->Bans.Last()),
				Reason.IsEmpty() ? TEXT("none given") : *Reason));
		}
	}
}

bool UDAAdminSubsystem::Unban(const FString& PlayerIdOrName)
{
	LoadModeration();
	const int32 Removed = Moderation->Bans.RemoveAll([&PlayerIdOrName](const FDAAdminSanction& S) { return Matches(S, PlayerIdOrName); });
	if (Removed > 0)
	{
		SaveModeration();
	}
	return Removed > 0;
}

void UDAAdminSubsystem::Mute(const FString& PlayerId, const FString& Name, const FString& Reason, const FString& By, FDateTime Until)
{
	LoadModeration();
	AddSanction(Moderation->Mutes, PlayerId, Name, Reason, By, Until);
	SaveModeration();
	PushMuteToChat(PlayerId);
}

bool UDAAdminSubsystem::Unmute(const FString& PlayerIdOrName)
{
	LoadModeration();
	TArray<FString> Lifted;
	for (const FDAAdminSanction& S : Moderation->Mutes)
	{
		if (Matches(S, PlayerIdOrName))
		{
			Lifted.AddUnique(S.PlayerId);
		}
	}
	const int32 Removed = Moderation->Mutes.RemoveAll([&PlayerIdOrName](const FDAAdminSanction& S) { return Matches(S, PlayerIdOrName); });
	if (Removed > 0)
	{
		SaveModeration();
	}
	for (const FString& LiftedId : Lifted)
	{
		PushMuteToChat(LiftedId);
	}
	return Removed > 0;
}

bool UDAAdminSubsystem::IsMuted(const FString& PlayerId) const
{
	const_cast<UDAAdminSubsystem*>(this)->LoadModeration();
	const FDateTime Now = FDateTime::UtcNow();
	return Moderation->Mutes.ContainsByPredicate([&PlayerId, &Now](const FDAAdminSanction& S) { return S.PlayerId == PlayerId && IsLive(S, Now); });
}

TArray<FString> UDAAdminSubsystem::DescribeSanctions(bool bBans) const
{
	const_cast<UDAAdminSubsystem*>(this)->LoadModeration();
	TArray<FString> Out;
	const FDateTime Now = FDateTime::UtcNow();
	for (const FDAAdminSanction& S : bBans ? Moderation->Bans : Moderation->Mutes)
	{
		if (IsLive(S, Now))
		{
			Out.Add(FString::Printf(TEXT("%s (%s), %s, by %s: %s"), *S.Name, *S.PlayerId, *UntilText(S), *S.By,
				S.Reason.IsEmpty() ? TEXT("no reason") : *S.Reason));
		}
	}
	return Out;
}

TArray<FString> UDAAdminSubsystem::DescribeSavedRoles() const
{
	const_cast<UDAAdminSubsystem*>(this)->LoadModeration();
	TArray<FString> Out;
	for (const FDAAdminSavedRole& R : Moderation->Roles)
	{
		Out.Add(FString::Printf(TEXT("%s (%s): %s, by %s on %s"), *R.Name, *R.PlayerId, *DAAdmin::RoleName(R.Role), *R.By, *R.At));
	}
	return Out;
}
