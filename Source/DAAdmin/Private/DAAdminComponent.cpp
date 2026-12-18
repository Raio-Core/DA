// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "DAAdmin.h"
#include "DAAdminBlock.h"
#include "DAAdminSettings.h"
#include "DAAdminSubsystem.h"
#include "DAGameplayTags.h"
#include "Engine/Console.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UDAAdminComponent::UDAAdminComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAAdminComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// The controller only replicates to its owner, so these never reach anyone else.
	DOREPLIFETIME(UDAAdminComponent, Role);
	DOREPLIFETIME(UDAAdminComponent, Movement);
	DOREPLIFETIME(UDAAdminComponent, bGodMode);
	DOREPLIFETIME(UDAAdminComponent, SpeedScale);
}

void UDAAdminComponent::BeginPlay()
{
	Super::BeginPlay();
#if WITH_DA_ADMIN
	if (AController* Controller = Cast<AController>(GetOwner()); Controller && Controller->HasAuthority())
	{
		Controller->OnPossessedPawnChanged.AddUniqueDynamic(this, &UDAAdminComponent::HandlePossessedPawnChanged);
	}
#endif
}

void UDAAdminComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WatchTimer);
	}
	if (bGodMode && GetOwner() && GetOwner()->HasAuthority())
	{
		ServerSetGodMode(false);
	}
	Super::EndPlay(EndPlayReason);
}

UDAAdminComponent* UDAAdminComponent::FindFor(const AActor* Controller)
{
#if WITH_DA_ADMIN
	return Controller ? Controller->FindComponentByClass<UDAAdminComponent>() : nullptr;
#else
	return nullptr;
#endif
}

// ---- Client ----

void UDAAdminComponent::RequestCommand(const FString& CommandLine)
{
#if WITH_DA_ADMIN
	// On a listen server or standalone game this runs locally; on a client it goes to the server as plain text.
	ServerRunCommand(CommandLine.Left(DAAdminLimits::MaxCommandLineLength + 1));
#endif
}

void UDAAdminComponent::ServerRunCommand_Implementation(const FString& CommandLine)
{
#if WITH_DA_ADMIN
	RunOnServer(CommandLine);
#endif
}

void UDAAdminComponent::RunOnServer(const FString& CommandLine)
{
#if WITH_DA_ADMIN
	if (UDAAdminSubsystem* Admin = UDAAdminSubsystem::GetServer(this))
	{
		Admin->RunCommand(*this, CommandLine);
	}
#endif
}

void UDAAdminComponent::ClientReceiveReply_Implementation(bool bSucceeded, const FString& Command, const TArray<FString>& Lines)
{
	BroadcastReply(bSucceeded, Command, Lines);
	// Also print to the in-game console and log, so console users see the answer without the panel.
	UConsole* Console = GEngine && GEngine->GameViewport ? GEngine->GameViewport->ViewportConsole : nullptr;
	for (const FString& Line : Lines)
	{
		UE_LOG(LogDAAdmin, Display, TEXT("%s"), *Line);
		if (Console)
		{
			Console->OutputText(Line);
		}
	}
}

void UDAAdminComponent::ClientReceiveWatch_Implementation(const FString& Command, const TArray<FString>& Lines)
{
	OnWatchNative.Broadcast(Command, Lines);
#if WITH_DA_ADMIN
	if (!bLocalPanelOpen && GEngine && GetDefault<UDAAdminSettings>()->bShowWatchOnScreen)
	{
		// One on-screen block, replaced each second (same key).
		const uint64 Key = static_cast<uint64>(GetUniqueID()) + 0xDA00000000ull;
		GEngine->AddOnScreenDebugMessage(Key, WatchIntervalSeconds * 1.5f, FColor(230, 200, 120), FString::Join(Lines, TEXT("\n")));
	}
#endif
}

void UDAAdminComponent::BroadcastReply(bool bSucceeded, const FString& Command, const TArray<FString>& Lines)
{
	OnReplyNative.Broadcast(bSucceeded, Command, Lines);
	OnReply.Broadcast(bSucceeded, Command, Lines);
}

// ---- Server ----

void UDAAdminComponent::ServerSetRole(EDAAdminRole NewRole)
{
	if (Role != NewRole)
	{
		Role = NewRole;
		if (AActor* Owner = GetOwner())
		{
			Owner->ForceNetUpdate();
		}
	}
	// Losing the role ends what the role allowed.
	if (Role == EDAAdminRole::None)
	{
		StopWatch();
	}
}

void UDAAdminComponent::SendReply(const FDAAdminReply& Reply, bool bFromWatch)
{
	// Client RPCs on a locally controlled controller run right here, so this also serves the listen-server host.
	if (bFromWatch)
	{
		ClientReceiveWatch(Reply.Command, Reply.Lines);
	}
	else
	{
		ClientReceiveReply(Reply.Succeeded(), Reply.Command, Reply.Lines);
	}
}

void UDAAdminComponent::ServerApplyMovement(EDAAdminMovement NewMovement, float NewSpeedScale)
{
	Movement = NewMovement;
	SpeedScale = FMath::Clamp(NewSpeedScale, 0.1f, 10.f);
	ApplyMovementLocally(Movement, SpeedScale);
	// The owning client predicts its own movement, so it has to agree or the server would keep correcting it.
	ClientApplyMovement(Movement, SpeedScale);
}

void UDAAdminComponent::ClientApplyMovement_Implementation(EDAAdminMovement NewMovement, float NewSpeedScale)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		ApplyMovementLocally(NewMovement, NewSpeedScale);
	}
}

void UDAAdminComponent::ApplyMovementLocally(EDAAdminMovement NewMovement, float NewSpeedScale)
{
	const APlayerController* Controller = Cast<APlayerController>(GetOwner());
	ACharacter* Character = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
	UCharacterMovementComponent* Moves = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Moves)
	{
		return;
	}
	if (!bHaveBaseSpeeds || BaseSpeedsPawn.Get() != Character)
	{
		bHaveBaseSpeeds = true;
		BaseSpeedsPawn = Character;
		BaseWalkSpeed = Moves->MaxWalkSpeed;
		BaseFlySpeed = Moves->MaxFlySpeed;
	}
	Moves->MaxWalkSpeed = BaseWalkSpeed * NewSpeedScale;
	Moves->MaxFlySpeed = FMath::Max(BaseFlySpeed, BaseWalkSpeed) * NewSpeedScale;

	switch (NewMovement)
	{
	case EDAAdminMovement::Fly:
		Character->SetActorEnableCollision(true);
		Moves->SetMovementMode(MOVE_Flying);
		break;
	case EDAAdminMovement::Noclip:
		Character->SetActorEnableCollision(false);
		Moves->SetMovementMode(MOVE_Flying);
		break;
	case EDAAdminMovement::Normal:
	default:
		Character->SetActorEnableCollision(true);
		if (Moves->MovementMode == MOVE_Flying)
		{
			// Falling lands normally wherever the player is.
			Moves->SetMovementMode(MOVE_Falling);
		}
		break;
	}
}

void UDAAdminComponent::HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	// A respawned body starts normal; the flags follow so the panel does not show a stale state.
	Movement = EDAAdminMovement::Normal;
	SpeedScale = 1.f;
	bHaveBaseSpeeds = false;
	BaseSpeedsPawn.Reset();
}

void UDAAdminComponent::ServerSetGodMode(bool bEnable)
{
	if (bEnable == bGodMode)
	{
		return;
	}
	const APlayerController* Controller = Cast<APlayerController>(GetOwner());
	// The player state owns the ability system, so the tag (and god mode) lasts through respawn.
	UAbilitySystemComponent* ASC = Controller ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Controller->PlayerState) : nullptr;
	if (!ASC)
	{
		return;
	}
	// Loose tags count, so this never cancels a dodge's own i-frames (or the other way round).
	if (bEnable)
	{
		ASC->AddLooseGameplayTag(DAGameplayTags::State_Invulnerable);
	}
	else
	{
		ASC->RemoveLooseGameplayTag(DAGameplayTags::State_Invulnerable);
	}
	bGodMode = bEnable;
}

void UDAAdminComponent::StartWatch(const FString& CommandLine)
{
	WatchLine = CommandLine;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(WatchTimer, this, &UDAAdminComponent::TickWatch, WatchIntervalSeconds, true, 0.f);
	}
}

void UDAAdminComponent::StopWatch()
{
	WatchLine.Reset();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WatchTimer);
	}
}

void UDAAdminComponent::TickWatch()
{
#if WITH_DA_ADMIN
	UDAAdminSubsystem* Admin = UDAAdminSubsystem::GetServer(this);
	if (!Admin || WatchLine.IsEmpty())
	{
		StopWatch();
		return;
	}
	// Runs through the full dispatch every time, so a role lost mid-watch stops it.
	Admin->RunCommand(*this, WatchLine, /*bFromWatch*/ true);
#endif
}

void UDAAdminComponent::RememberPlacement(const TArray<AActor*>& Actors)
{
	TArray<TWeakObjectPtr<AActor>> Group;
	for (AActor* Actor : Actors)
	{
		Group.Add(Actor);
	}
	PlacedGroups.Add(MoveTemp(Group));
	// A long session keeps only the latest hundred placements undoable.
	if (PlacedGroups.Num() > 100)
	{
		PlacedGroups.RemoveAt(0);
	}
}

int32 UDAAdminComponent::UndoPlacement()
{
	while (PlacedGroups.Num() > 0)
	{
		const TArray<TWeakObjectPtr<AActor>> Group = PlacedGroups.Pop();
		int32 Removed = 0;
		for (const TWeakObjectPtr<AActor>& Entry : Group)
		{
			if (AActor* Actor = Entry.Get())
			{
				Actor->Destroy();
				++Removed;
			}
		}
		if (Removed > 0)
		{
			return Removed;
		}
	}
	return 0;
}
