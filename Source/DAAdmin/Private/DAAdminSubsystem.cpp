// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminSubsystem.h"

#include "DAAdmin.h"
#include "DAAdminComponent.h"
#include "DAAdminSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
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
}

void UDAAdminSubsystem::Deinitialize()
{
	FGameModeEvents::GameModePostLoginEvent.Remove(PostLoginHandle);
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

void UDAAdminSubsystem::SetSessionRole(APlayerController* PlayerController, EDAAdminRole NewRole)
{
	if (!PlayerController || !IsServerWorld())
	{
		return;
	}
	SessionRoles.Add(SessionKey(PlayerController), NewRole);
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
