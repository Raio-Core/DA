// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUISubsystem.h"

#include "Components/InputComponent.h"
#include "DAPlayerState.h"
#include "DAUI.h"
#include "DAUIHud.h"
#include "DAUIMinimap.h"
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
		// Clicks pass through the HUD except where a child takes them (the minimap, while a screen is open).
		Hud->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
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
	PC->InputComponent->BindKey(EKeys::N, IE_Pressed, this, &UDAUISubsystem::ToggleMinimap);
	PC->InputComponent->BindKey(EKeys::Equals, IE_Pressed, this, &UDAUISubsystem::ZoomMinimapIn);
	PC->InputComponent->BindKey(EKeys::Add, IE_Pressed, this, &UDAUISubsystem::ZoomMinimapIn);
	PC->InputComponent->BindKey(EKeys::Hyphen, IE_Pressed, this, &UDAUISubsystem::ZoomMinimapOut);
	PC->InputComponent->BindKey(EKeys::Subtract, IE_Pressed, this, &UDAUISubsystem::ZoomMinimapOut);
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
		if (UDAUIMinimap* Minimap = GetMinimap())
		{
			Minimap->SetEditable(true);
		}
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
	if (UDAUIMinimap* Minimap = GetMinimap())
	{
		Minimap->SetEditable(false);
	}
}

UDAUIMinimap* UDAUISubsystem::GetMinimap() const
{
	return Hud ? Hud->GetMinimap() : nullptr;
}

void UDAUISubsystem::ToggleMinimap()
{
	if (UDAUIMinimap* Minimap = GetMinimap())
	{
		Minimap->ToggleShown();
	}
}

void UDAUISubsystem::ZoomMinimapIn()
{
	if (UDAUIMinimap* Minimap = GetMinimap())
	{
		Minimap->ZoomBy(1);
	}
}

void UDAUISubsystem::ZoomMinimapOut()
{
	if (UDAUIMinimap* Minimap = GetMinimap())
	{
		Minimap->ZoomBy(-1);
	}
}
