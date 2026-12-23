// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminComponent.h"
#include "DAAdminOverlayLayout.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "DAAdmin.h"
#include "DAAdminSettings.h"
#include "DAAdminSubsystem.h"
#include "DAGameplayTags.h"
#include "Debug/DebugDrawService.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Net/UnrealNetwork.h"

namespace
{
	constexpr int32 MaxLineLength = 512;
}

UDAAdminComponent::UDAAdminComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UDAAdminComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// The owner is a player controller, which only ever replicates to its own client.
	DOREPLIFETIME(UDAAdminComponent, Role);
	DOREPLIFETIME(UDAAdminComponent, bGodMode);
	DOREPLIFETIME(UDAAdminComponent, MoveMode);
	DOREPLIFETIME(UDAAdminComponent, SpeedMultiplier);
	DOREPLIFETIME(UDAAdminComponent, OverlayFlags);
}

UDAAdminComponent* UDAAdminComponent::FindFor(const AActor* ControllerOrPawn)
{
	if (const APawn* Pawn = Cast<APawn>(ControllerOrPawn))
	{
		ControllerOrPawn = Pawn->GetController();
	}
	return ControllerOrPawn ? ControllerOrPawn->FindComponentByClass<UDAAdminComponent>() : nullptr;
}

void UDAAdminComponent::BeginPlay()
{
	Super::BeginPlay();
	CommandTokens = GetDefault<UDAAdminSettings>()->MaxCommandsPerSecond;
	LastTokenTime = FPlatformTime::Seconds();
}

void UDAAdminComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (DrawHandle.IsValid())
	{
		UDebugDrawService::Unregister(DrawHandle);
		DrawHandle.Reset();
	}
	if (UAbilitySystemComponent* ASC = GodAbilitySystem.Get())
	{
		ASC->RemoveLooseGameplayTag(DAGameplayTags::State_Invulnerable);
	}
	GodAbilitySystem.Reset();
	Super::EndPlay(EndPlayReason);
}

void UDAAdminComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC)
	{
		return;
	}

	// Respawn or possession: carry the admin state over to the new body.
	APawn* Pawn = PC->GetPawn();
	if (Pawn != LastPawn.Get())
	{
		LastPawn = Pawn;
		if (GetOwnerRole() == ROLE_Authority)
		{
			ApplyGodMode();
		}
		ApplyMovement();
	}

	// Flying characters only get flat movement input from the normal controls; add up and down here.
	if (Pawn && MoveMode != EDAAdminMoveMode::Walk && PC->IsLocalController())
	{
		const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
		float Vertical = 0.f;
		if (Settings->FlyUpKey.IsValid() && PC->IsInputKeyDown(Settings->FlyUpKey))
		{
			Vertical += 1.f;
		}
		if (Settings->FlyDownKey.IsValid() && PC->IsInputKeyDown(Settings->FlyDownKey))
		{
			Vertical -= 1.f;
		}
		if (Vertical != 0.f)
		{
			Pawn->AddMovementInput(FVector::UpVector, Vertical);
		}
	}
}

// ---- Commands ----

void UDAAdminComponent::RunCommand(const FString& Line)
{
	const FString Trimmed = Line.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return;
	}
	ServerRunCommand(Trimmed.Left(MaxLineLength));
}

void UDAAdminComponent::ServerRunCommand_Implementation(const FString& Line)
{
	if (!ConsumeCommandToken())
	{
		SendResult(false, TEXT("Too many commands; wait a moment."));
		return;
	}
	UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(this);
	if (!Admin)
	{
		SendResult(false, TEXT("The admin suite is not running in this world."));
		return;
	}
	const FDAAdminResult Result = Admin->RunCommand(Cast<APlayerController>(GetOwner()), Line.Left(MaxLineLength));
	SendResult(Result.bOk, Result.Message);
}

bool UDAAdminComponent::ConsumeCommandToken()
{
	const double Rate = FMath::Max(1, GetDefault<UDAAdminSettings>()->MaxCommandsPerSecond);
	const double Now = FPlatformTime::Seconds();
	CommandTokens = FMath::Min(Rate, CommandTokens + (Now - LastTokenTime) * Rate);
	LastTokenTime = Now;
	if (CommandTokens < 1.0)
	{
		return false;
	}
	CommandTokens -= 1.0;
	return true;
}

void UDAAdminComponent::SendResult(bool bOk, const FString& Message)
{
	ClientCommandResult(bOk, Message);
}

void UDAAdminComponent::ClientCommandResult_Implementation(bool bOk, const FString& Message)
{
	ShowResultLocally(bOk, Message);
}

void UDAAdminComponent::ShowResultLocally(bool bOk, const FString& Message)
{
	if (bOk)
	{
		UE_LOG(LogDAAdmin, Display, TEXT("%s"), *Message);
	}
	else
	{
		UE_LOG(LogDAAdmin, Warning, TEXT("%s"), *Message);
	}

#if !UE_BUILD_SHIPPING
	const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
	if (Settings->bShowResultsOnScreen && GEngine && !Message.IsEmpty())
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, Settings->OnScreenSeconds,
			bOk ? FColor(230, 200, 120) : FColor(240, 110, 90), Message);
	}
#endif

	OnCommandResult.Broadcast(bOk, Message);
}

// ---- State ----

void UDAAdminComponent::SetRole(EDAAdminRole NewRole)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}
	const bool bChanged = Role != NewRole;
	Role = NewRole;

	// Losing staff rights also drops the powers that came with them.
	if (Role < EDAAdminRole::GameMaster)
	{
		SetGodMode(false);
		SetMoveMode(EDAAdminMoveMode::Walk);
		SetSpeedMultiplier(1.f);
	}
	// Overlays are fed only to staff; a demoted player would otherwise keep the last labels drawn forever.
	if (!IsStaff() && OverlayFlags != 0)
	{
		SetOverlayFlags(0);
	}

	if (bChanged)
	{
		OnRep_Role(); // listen server and standalone players never receive their own replication
	}
}

void UDAAdminComponent::OnRep_Role()
{
	OnRoleChanged.Broadcast(Role);
}

void UDAAdminComponent::SetGodMode(bool bEnabled)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}
	bGodMode = bEnabled;
	ApplyGodMode();
}

void UDAAdminComponent::SetMoveMode(EDAAdminMoveMode NewMode)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}
	MoveMode = NewMode;
	ApplyMovement();
}

void UDAAdminComponent::SetSpeedMultiplier(float NewMultiplier)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}
	SpeedMultiplier = FMath::Clamp(NewMultiplier, 0.1f, GetDefault<UDAAdminSettings>()->MaxSpeedMultiplier);
	ApplyMovement();
}

void UDAAdminComponent::OnRep_Movement()
{
	ApplyMovement();
}

void UDAAdminComponent::ApplyGodMode()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UAbilitySystemComponent* Wanted = (bGodMode && PC && PC->GetPawn())
		? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PC->GetPawn())
		: nullptr;

	if (GodAbilitySystem.Get() == Wanted)
	{
		return;
	}
	// Loose tags are counted, so dodge i-frames adding and removing the same tag do not cancel god mode.
	if (UAbilitySystemComponent* Old = GodAbilitySystem.Get())
	{
		Old->RemoveLooseGameplayTag(DAGameplayTags::State_Invulnerable);
	}
	if (Wanted)
	{
		Wanted->AddLooseGameplayTag(DAGameplayTags::State_Invulnerable);
	}
	GodAbilitySystem = Wanted;
}

void UDAAdminComponent::ApplyMovement()
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	ACharacter* Character = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Move)
	{
		return;
	}

	if (BaseValuesPawn.Get() != Character)
	{
		BaseValuesPawn = Character;
		BaseMaxWalkSpeed = Move->MaxWalkSpeed;
		BaseMaxFlySpeed = Move->MaxFlySpeed;
	}

	Move->MaxWalkSpeed = BaseMaxWalkSpeed * SpeedMultiplier;

	switch (MoveMode)
	{
	case EDAAdminMoveMode::Walk:
		Character->SetActorEnableCollision(true);
		Move->MaxFlySpeed = BaseMaxFlySpeed;
		if (Move->bCheatFlying || Move->MovementMode == MOVE_Flying)
		{
			Move->bCheatFlying = false;
			Move->SetMovementMode(MOVE_Falling);
		}
		break;

	case EDAAdminMoveMode::Fly:
	case EDAAdminMoveMode::Ghost:
		Character->SetActorEnableCollision(MoveMode == EDAAdminMoveMode::Fly);
		Move->MaxFlySpeed = GetDefault<UDAAdminSettings>()->FlySpeed * SpeedMultiplier;
		Move->bCheatFlying = true;
		Move->SetMovementMode(MOVE_Flying);
		break;
	}
}

// ---- Overlays ----

void UDAAdminComponent::SetOverlayFlags(uint8 NewFlags)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}
	OverlayFlags = NewFlags;
	OnRep_Overlays(); // a listen-server or standalone owner gets no replication of its own
}

void UDAAdminComponent::OnRep_Overlays()
{
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	const bool bWantNav = (OverlayFlags & EDAAdminOverlay::Nav) != 0;
	if (bWantNav != bNavShown)
	{
		PC->ConsoleCommand(TEXT("show Navigation"), /*bWriteToLog*/ false); // the show flag is a toggle
		bNavShown = bWantNav;
	}

	const bool bWantDraw = (OverlayFlags & EDAAdminOverlay::All) != 0;
	if (bWantDraw && !DrawHandle.IsValid())
	{
		DrawHandle = UDebugDrawService::Register(TEXT("Game"), FDebugDrawDelegate::CreateUObject(this, &UDAAdminComponent::DrawOverlay));
	}
	else if (!bWantDraw && DrawHandle.IsValid())
	{
		UDebugDrawService::Unregister(DrawHandle);
		DrawHandle.Reset();
		OverlayEntries.Reset();
		OverlayHudLines.Reset();
	}
}

void UDAAdminComponent::ClientOverlayData_Implementation(const TArray<FDAAdminOverlayEntry>& Entries, const TArray<FString>& HudLines)
{
	OverlayEntries = Entries;
	OverlayHudLines = HudLines;
}

void UDAAdminComponent::DrawOverlay(UCanvas* Canvas, APlayerController* PC)
{
	APlayerController* Owner = Cast<APlayerController>(GetOwner());
	if (!Canvas || !Owner || (PC && PC != Owner) || !GEngine)
	{
		return;
	}
	UFont* Font = GEngine->GetSmallFont();
	const float LineHeight = 14.f;

	// The server sends labels nearest first, so near labels keep their place and farther ones are lifted out of the way
	// (or left out) instead of piling on top of each other in a crowd.
	TArray<FDAAdminLabelRect> Placed;
	for (const FDAAdminOverlayEntry& Entry : OverlayEntries)
	{
		const FVector Screen = Canvas->Project(FVector(Entry.Location));
		if (Screen.Z <= 0.f)
		{
			continue; // behind the camera
		}
		TArray<FString> Lines;
		Entry.Text.ParseIntoArrayLines(Lines);
		TArray<float> Widths;
		float MaxWidth = 0.f;
		for (const FString& Line : Lines)
		{
			float Width = 0.f, Height = 0.f;
			Canvas->StrLen(Font, Line, Width, Height);
			Widths.Add(Width);
			MaxWidth = FMath::Max(MaxWidth, Width);
		}
		FDAAdminLabelRect Box;
		Box.Left = Screen.X - MaxWidth * 0.5f;
		Box.Right = Screen.X + MaxWidth * 0.5f;
		Box.Bottom = Screen.Y;
		Box.Top = Screen.Y - LineHeight * Lines.Num();
		if (!DAAdminOverlayLayout::Place(Placed, Box, /*Gap*/ 2.f, /*MaxLift*/ LineHeight * 8.f))
		{
			continue;
		}
		Placed.Add(Box);
		float Y = Box.Top;
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			Canvas->SetDrawColor(FColor(0, 0, 0, 200));
			Canvas->DrawText(Font, Lines[i], Screen.X - Widths[i] * 0.5f + 1.f, Y + 1.f);
			Canvas->SetDrawColor(Entry.Color);
			Canvas->DrawText(Font, Lines[i], Screen.X - Widths[i] * 0.5f, Y);
			Y += LineHeight;
		}
	}

	// HUD lines: the server's, then this client's own frame rate and ping.
	TArray<FString> Hud = OverlayHudLines;
	if ((OverlayFlags & EDAAdminOverlay::Perf) != 0)
	{
		const UWorld* World = GetWorld();
		const float Delta = World ? World->GetDeltaSeconds() : 0.f;
		const APlayerState* PS = Owner->PlayerState;
		Hud.Add(FString::Printf(TEXT("Client: %.0f fps (%.1f ms), ping %.0f ms"),
			Delta > 0.f ? 1.f / Delta : 0.f, Delta * 1000.f, PS ? PS->GetPingInMilliseconds() : 0.f));
	}
	float Y = 110.f;
	for (const FString& Line : Hud)
	{
		Canvas->SetDrawColor(FColor(0, 0, 0, 200));
		Canvas->DrawText(Font, Line, 21.f, Y + 1.f);
		Canvas->SetDrawColor(FColor(240, 210, 140));
		Canvas->DrawText(Font, Line, 20.f, Y);
		Y += LineHeight;
	}
}
