// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminSubsystem.h"

#include "DAAdmin.h"
#include "DAAdminBlock.h"
#include "DAAdminBuiltins.h"
#include "DAAdminCommandsInternal.h"
#include "DAAdminComponent.h"
#include "DAAdminSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformTime.h"
#include "Infamy/DAInfamyTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"

UDAAdminSubsystem* UDAAdminSubsystem::GetServer(const UObject* WorldContextObject)
{
#if WITH_DA_ADMIN
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_Client)
	{
		return nullptr;
	}
	return World->GetSubsystem<UDAAdminSubsystem>();
#else
	return nullptr;
#endif
}

bool UDAAdminSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if WITH_DA_ADMIN
	return Super::ShouldCreateSubsystem(Outer);
#else
	return false;
#endif
}

bool UDAAdminSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDAAdminSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if WITH_DA_ADMIN
	bDisabledByCommandLine = FParse::Param(FCommandLine::Get(), TEXT("DANoAdmin"));
	FString Ids;
	if (FParse::Value(FCommandLine::Get(), TEXT("DAAdminIds="), Ids, /*bShouldStopOnSeparator*/ false))
	{
		Ids.ParseIntoArray(CommandLineIds, TEXT(","), /*InCullEmpty*/ true);
		for (FString& Id : CommandLineIds)
		{
			Id.TrimStartAndEndInline();
		}
	}
	BuildRegistry();
	PostLoginHandle = FGameModeEvents::GameModePostLoginEvent.AddUObject(this, &UDAAdminSubsystem::HandlePostLogin);
#endif
}

void UDAAdminSubsystem::Deinitialize()
{
#if WITH_DA_ADMIN
	FGameModeEvents::GameModePostLoginEvent.Remove(PostLoginHandle);
#endif
	Super::Deinitialize();
}

void UDAAdminSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
#if WITH_DA_ADMIN
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}
	// Controllers that logged in before begin play (the listen-server host in some start-up orders).
	for (FConstPlayerControllerIterator It = InWorld.GetPlayerControllerIterator(); It; ++It)
	{
		AttachTo(It->Get());
	}
	UE_LOG(LogDAAdmin, Log, TEXT("Admin suite active on this server (%d commands). Disable with -DANoAdmin or DarkAge Admin settings."),
		DAAdminBuiltins::GetSpecs().Num());
#endif
}

void UDAAdminSubsystem::HandlePostLogin(AGameModeBase* GameMode, APlayerController* NewPlayer)
{
	// The event is global: ignore logins in other worlds (other PIE instances).
	if (GameMode && GameMode->GetWorld() == GetWorld())
	{
		AttachTo(NewPlayer);
	}
}

void UDAAdminSubsystem::AttachTo(APlayerController* Controller)
{
#if WITH_DA_ADMIN
	if (!Controller || UDAAdminComponent::FindFor(Controller))
	{
		return;
	}
	UDAAdminComponent* Component = NewObject<UDAAdminComponent>(Controller, TEXT("DAAdmin"));
	Component->SetIsReplicated(true);
	Component->RegisterComponent();
	const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
	Component->GridSize = Settings->DefaultGridSize;
	Component->YawStep = Settings->DefaultYawStep;
	const EDAAdminRole Role = RefreshRole(*Component);
	if (Role != EDAAdminRole::None)
	{
		UE_LOG(LogDAAdmin, Log, TEXT("%s joined with admin role %s"), *DescribePlayer(Controller), FDAAdminPermissions::RoleName(Role));
	}
#endif
}

FDAAdminRolePolicy UDAAdminSubsystem::BuildPolicy() const
{
	const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
	FDAAdminRolePolicy Policy;
	Policy.bAdminAllowed = WITH_DA_ADMIN && Settings->bEnabled && !bDisabledByCommandLine;
	Policy.Grants = Settings->Grants;
	Policy.CommandLineIds = CommandLineIds;
	Policy.bGrantLocalHost = Settings->bGrantLocalHost;
	Policy.LocalHostRole = Settings->LocalHostRole;
	Policy.bGrantEveryoneInEditor = Settings->bGrantEveryoneInEditor;
	Policy.EditorRole = Settings->EditorRole;
	return Policy;
}

EDAAdminRole UDAAdminSubsystem::RefreshRole(UDAAdminComponent& Component) const
{
	const APlayerController* Controller = Cast<APlayerController>(Component.GetOwner());
	const UWorld* World = GetWorld();
	FDAAdminRoleInputs Inputs;
	if (Controller)
	{
		bool bStable = false;
		const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(Controller->PlayerState, &bStable);
		// A session-only ID ("Session:<n>") changes between runs, so a config grant must never match it.
		Inputs.PlayerId = bStable ? Key.ToString() : FString();
		Inputs.bIsLocalHost = Controller->IsLocalController() && World && World->GetNetMode() != NM_DedicatedServer;
	}
	Inputs.bIsEditorWorld = World && World->IsPlayInEditor();
	Inputs.SessionGrant = Component.GetSessionGrant();
	const EDAAdminRole Role = FDAAdminPermissions::ResolveRole(Inputs, BuildPolicy());
	Component.ServerSetRole(Role);
	return Role;
}

void UDAAdminSubsystem::BuildRegistry()
{
#if WITH_DA_ADMIN
	const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
	for (FDAAdminCommandSpec Spec : DAAdminBuiltins::GetSpecs())
	{
		for (const FDAAdminRoleOverride& Override : Settings->RoleOverrides)
		{
			if (FDAAdminCommandLine::ToLowerAscii(Override.Command) == Spec.Name)
			{
				Spec.RequiredRole = FDAAdminPermissions::ApplyOverride(Spec.RequiredRole, Override.Role, Spec.bMutates);
			}
		}
		Registry.AddSpec(Spec);
	}
	DAAdminCommands::BindAll(Registry, *this);
	DAAdminDebugViews::BindAll(Registry, *this);
	for (const FDAAdminCommandSpec& Spec : DAAdminBuiltins::GetSpecs())
	{
		if (!Registry.IsBound(Spec.Name))
		{
			UE_LOG(LogDAAdmin, Warning, TEXT("Admin command '%s' has no server handler."), *Spec.Name);
		}
	}
#endif
}

void UDAAdminSubsystem::RunCommand(UDAAdminComponent& Caller, const FString& CommandLine, bool bFromWatch)
{
#if WITH_DA_ADMIN
	APlayerController* Controller = Cast<APlayerController>(Caller.GetOwner());
	if (!Controller)
	{
		return;
	}
	const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
	if (!bFromWatch && !Caller.GetRateLimiter().TryConsume(FPlatformTime::Seconds(), Settings->CommandsPerSecond, Settings->CommandBurst))
	{
		FDAAdminReply Reply;
		Reply.Result = EDAAdminDispatchResult::RateLimited;
		Reply.Add(TEXT("Too many commands; wait a moment."));
		Caller.SendReply(Reply, false);
		return;
	}

	FDAAdminInvocation Invocation;
	Invocation.Caller = Controller;
	Invocation.World = GetWorld();
	Invocation.Role = RefreshRole(Caller);
	Invocation.CallerLabel = DescribePlayer(Controller);

	const FDAAdminReply Reply = Registry.Dispatch(Invocation, CommandLine);
	const FDAAdminCommandSpec* Spec = Reply.Command.IsEmpty() ? nullptr : Registry.Find(Reply.Command);
	if (Reply.Result == EDAAdminDispatchResult::NotPermitted)
	{
		Audit(FString::Printf(TEXT("REFUSED %s [%s]: %s"), *Invocation.CallerLabel, FDAAdminPermissions::RoleName(Invocation.Role), *CommandLine));
	}
	else if (Spec && Spec->bMutates && (Reply.Result == EDAAdminDispatchResult::Ok || Reply.Result == EDAAdminDispatchResult::Failed))
	{
		Audit(FString::Printf(TEXT("%s %s [%s]: %s"), Reply.Succeeded() ? TEXT("RAN") : TEXT("FAILED"), *Invocation.CallerLabel,
			FDAAdminPermissions::RoleName(Invocation.Role), *CommandLine));
	}

	if (bFromWatch && !Reply.Succeeded())
	{
		Caller.StopWatch();
	}
	Caller.SendReply(Reply, bFromWatch && Reply.Succeeded());
#endif
}

void UDAAdminSubsystem::Audit(const FString& Entry)
{
	const FString Stamped = FString::Printf(TEXT("%s %s"), *FDateTime::UtcNow().ToString(TEXT("%H:%M:%S")), *Entry.Left(DAAdminLimits::MaxCommandLineLength + 128));
	AuditLog.Add(Stamped);
	UE_LOG(LogDAAdmin, Display, TEXT("AUDIT %s"), *Stamped);
}

void UDAAdminSubsystem::RegisterBlock(AActor* Block)
{
	Blocks.RemoveAll([](const TWeakObjectPtr<AActor>& Entry) { return !Entry.IsValid(); });
	Blocks.Add(Block);
	const int32 Max = FMath::Max(1, GetDefault<UDAAdminSettings>()->MaxBlocks);
	while (Blocks.Num() > Max)
	{
		if (AActor* Oldest = Blocks[0].Get())
		{
			Oldest->Destroy();
		}
		Blocks.RemoveAt(0);
	}
}

int32 UDAAdminSubsystem::ClearBlocks()
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& Entry : Blocks)
	{
		if (AActor* Block = Entry.Get())
		{
			Block->Destroy();
			++Count;
		}
	}
	Blocks.Reset();
	return Count;
}

int32 UDAAdminSubsystem::NumBlocks() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& Entry : Blocks)
	{
		Count += Entry.IsValid() ? 1 : 0;
	}
	return Count;
}

FString UDAAdminSubsystem::GetPlayerIdText(const APlayerState* PlayerState)
{
	return FDAPlayerKey::FromPlayerState(PlayerState).ToString();
}

FString UDAAdminSubsystem::DescribePlayer(const APlayerController* Controller)
{
	const APlayerState* PlayerState = Controller ? Controller->PlayerState.Get() : nullptr;
	if (!PlayerState)
	{
		return GetNameSafe(Controller);
	}
	return FString::Printf(TEXT("%s (#%d, %s)"), *PlayerState->GetPlayerName(), PlayerState->GetPlayerId(), *GetPlayerIdText(PlayerState));
}
