// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUISubsystem.h"

#include "Components/InputComponent.h"
#include "DAPlayerState.h"
#include "DAUI.h"
#include "DAUIHud.h"
#include "DAUIMinimap.h"
#include "DAUIMinimapSettings.h"
#include "DAUIRoot.h"
#include "DAUISettings.h"
#include "DAUITheme.h"
#include "DAUIWidgets.h"
#include "Misc/PackageName.h"
#include "Interaction/DAInteractable.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

bool UDAUISubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return Super::ShouldCreateSubsystem(Outer) && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

bool UDAUISubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDAUISubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDAUISubsystem, STATGROUP_Tickables);
}

void UDAUISubsystem::Deinitialize()
{
	DAUIBuild::SetTheme(nullptr);
	if (Root)
	{
		Root->RemoveFromParent();
		Root = nullptr;
	}
	if (Hud)
	{
		Hud->RemoveFromParent();
		Hud = nullptr;
	}
	Super::Deinitialize();
}

void UDAUISubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// The pawn, controller and player state arrive at different times, and the controller can change on travel.
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	if (BoundController.Get() != PC)
	{
		if (Root)
		{
			Root->RemoveFromParent();
			Root = nullptr;
			bOpen = false;
		}
		if (Hud)
		{
			Hud->RemoveFromParent();
			Hud = nullptr;
		}
		BoundController = nullptr;
		bKeysBound = false;
	}
	if (!Root && Cast<ADAPlayerState>(PC->PlayerState))
	{
		TryCreate();
	}
	if (Root && BoundController.Get() == PC && PC->InputComponent && !bKeysBound)
	{
		BindKeys(PC);
	}

	if (Hud && Hud->GetMinimap())
	{
		Hud->GetMinimap()->SetWindowOpen(bOpen);
	}

	// Look for something to interact with a few times a second, not every frame.
	SecondsSinceInteractScan += DeltaTime;
	if (Root && SecondsSinceInteractScan >= 0.1f)
	{
		SecondsSinceInteractScan = 0.f;
		UpdateInteraction();
	}
}

void UDAUISubsystem::UpdateInteraction()
{
	APlayerController* PC = BoundController.Get();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	AActor* Found = nullptr;
	FText Prompt;
	if (Pawn && !bOpen && GetWorld())
	{
		FVector Location;
		FRotator Rotation;
		PC->GetPlayerViewPoint(Location, Rotation);
		constexpr float MaxScan = 400.f;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DAUIInteract), false, Pawn);
		if (GetWorld()->SweepSingleByChannel(Hit, Location, Location + Rotation.Vector() * MaxScan, FQuat::Identity, ECC_Visibility,
			FCollisionShape::MakeSphere(30.f), Params))
		{
			AActor* HitActor = Hit.GetActor();
			if (const IDAInteractable* Interactable = Cast<IDAInteractable>(HitActor))
			{
				// Range is measured from the pawn, not the camera, so a far-back camera cannot extend reach.
				if (FVector::Dist(Pawn->GetActorLocation(), HitActor->GetActorLocation()) <= Interactable->GetInteractionRange())
				{
					Prompt = Interactable->GetInteractionPrompt(Pawn);
					if (!Prompt.IsEmpty())
					{
						Found = HitActor;
					}
				}
			}
		}
	}
	InteractTarget = Found;
	if (Hud)
	{
		Hud->SetInteractionPrompt(Found ? FText::Format(NSLOCTEXT("DAUI", "InteractPrompt", "[E] {0}"), Prompt) : FText::GetEmpty());
	}
}

void UDAUISubsystem::Interact()
{
	APlayerController* PC = BoundController.Get();
	AActor* Target = InteractTarget.Get();
	if (bOpen || !PC || !Target)
	{
		return;
	}
	if (IDAInteractable* Interactable = Cast<IDAInteractable>(Target))
	{
		Interactable->OnInteractLocal(PC->GetPawn());
	}
}

void UDAUISubsystem::TryCreate()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	TSubclassOf<UDAUIRoot> Class = RootClass.IsNull() ? nullptr : RootClass.LoadSynchronous();
	if (!Class)
	{
		Class = UDAUIRoot::StaticClass();
	}
	// The theme is optional: a missing or unset asset leaves the plain built-in look.
	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	Theme = nullptr;
	if (!Settings->Theme.IsNull() && FPackageName::DoesPackageExist(Settings->Theme.ToSoftObjectPath().GetLongPackageName()))
	{
		Theme = Settings->Theme.LoadSynchronous();
	}
	DAUIBuild::SetTheme(Theme);

	Root = CreateWidget<UDAUIRoot>(PC, Class);
	if (!Root)
	{
		return;
	}
	Hud = CreateWidget<UDAUIHud>(PC, UDAUIHud::StaticClass());
	if (Hud)
	{
		Hud->AddToViewport(10);
	}
	Root->AddToViewport(50);
	Root->SetVisibility(ESlateVisibility::Collapsed);
	BoundController = PC;
	bOpen = false;
	if (PC->InputComponent)
	{
		BindKeys(PC);
	}
}

void UDAUISubsystem::BindKeys(APlayerController* PC)
{
	bKeysBound = true;
	// Raw key bindings sit next to the Enhanced Input mapping contexts and do not change them.
	PC->InputComponent->BindKey(EKeys::I, IE_Pressed, this, &UDAUISubsystem::ToggleCharacter);
	PC->InputComponent->BindKey(EKeys::B, IE_Pressed, this, &UDAUISubsystem::ToggleMarket);
	PC->InputComponent->BindKey(EKeys::M, IE_Pressed, this, &UDAUISubsystem::ToggleMap);
	PC->InputComponent->BindKey(EKeys::J, IE_Pressed, this, &UDAUISubsystem::ToggleBounties);
	PC->InputComponent->BindKey(EKeys::E, IE_Pressed, this, &UDAUISubsystem::Interact);
	PC->InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &UDAUISubsystem::CloseWindow);

	const UDAUIMinimapSettings* Minimap = GetDefault<UDAUIMinimapSettings>();
	if (Minimap->bEnabled)
	{
		if (Minimap->ToggleKey.IsValid())
		{
			PC->InputComponent->BindKey(Minimap->ToggleKey, IE_Pressed, this, &UDAUISubsystem::HandleMinimapToggleKey);
		}
		if (Minimap->ZoomInKey.IsValid())
		{
			PC->InputComponent->BindKey(Minimap->ZoomInKey, IE_Pressed, this, &UDAUISubsystem::MinimapZoomIn);
		}
		if (Minimap->ZoomOutKey.IsValid())
		{
			PC->InputComponent->BindKey(Minimap->ZoomOutKey, IE_Pressed, this, &UDAUISubsystem::MinimapZoomOut);
		}
		PC->InputComponent->BindKey(EKeys::Add, IE_Pressed, this, &UDAUISubsystem::MinimapZoomIn);
		PC->InputComponent->BindKey(EKeys::Subtract, IE_Pressed, this, &UDAUISubsystem::MinimapZoomOut);
	}
}

void UDAUISubsystem::HandleMinimapToggleKey()
{
	UDAUIMinimap* Minimap = Hud ? Hud->GetMinimap() : nullptr;
	APlayerController* PC = BoundController.Get();
	if (!Minimap || !PC)
	{
		return;
	}
	const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
	if (Minimap->IsInLayoutMode())
	{
		SetMinimapLayoutMode(false);
	}
	else if (bShift)
	{
		SetMinimapLayoutMode(true);
	}
	else
	{
		Minimap->ToggleVisible();
	}
}

void UDAUISubsystem::MinimapZoomIn()
{
	if (UDAUIMinimap* Minimap = Hud ? Hud->GetMinimap() : nullptr)
	{
		Minimap->Zoom(-1);
	}
}

void UDAUISubsystem::MinimapZoomOut()
{
	if (UDAUIMinimap* Minimap = Hud ? Hud->GetMinimap() : nullptr)
	{
		Minimap->Zoom(1);
	}
}

bool UDAUISubsystem::IsMinimapLayoutMode() const
{
	const UDAUIMinimap* Minimap = Hud ? Hud->GetMinimap() : nullptr;
	return Minimap && Minimap->IsInLayoutMode();
}

void UDAUISubsystem::SetMinimapLayoutMode(bool bOn)
{
	UDAUIMinimap* Minimap = Hud ? Hud->GetMinimap() : nullptr;
	APlayerController* PC = BoundController.Get();
	if (!Minimap || !PC || Minimap->IsInLayoutMode() == bOn)
	{
		return;
	}
	if (bOn && bOpen)
	{
		CloseWindow();
	}
	Minimap->SetLayoutMode(bOn);
	if (bOn)
	{
		// The mouse is needed to drag; the game keeps its keys (the toggle key ends layout mode).
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(Minimap->TakeWidget());
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	else if (!bOpen)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}

void UDAUISubsystem::ToggleTab(int32 Index)
{
	if (!Root)
	{
		return;
	}
	if (bOpen && Root->GetCurrentTab() == Index)
	{
		CloseWindow();
		return;
	}
	OpenTab(Index);
}

void UDAUISubsystem::OpenTab(int32 Index)
{
	APlayerController* PC = BoundController.Get();
	if (!Root || !PC)
	{
		return;
	}
	SetMinimapLayoutMode(false);
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Root->ShowTab(Index);
	if (!bOpen)
	{
		bOpen = true;
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
}

void UDAUISubsystem::CloseWindow()
{
	APlayerController* PC = BoundController.Get();
	if (!Root || !bOpen)
	{
		return;
	}
	Root->NotifyClosed();
	Root->SetVisibility(ESlateVisibility::Collapsed);
	bOpen = false;
	if (PC)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}
