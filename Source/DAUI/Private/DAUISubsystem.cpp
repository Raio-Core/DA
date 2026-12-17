// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUISubsystem.h"

#include "Components/InputComponent.h"
#include "DAPlayerState.h"
#include "DAUI.h"
#include "DAUIRoot.h"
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
	if (Root)
	{
		Root->RemoveFromParent();
		Root = nullptr;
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
}

void UDAUISubsystem::TryCreate()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	TSubclassOf<UDAUIRoot> Class = RootClass.IsNull() ? nullptr : RootClass.LoadSynchronous();
	if (!Class)
	{
		Class = UDAUIRoot::StaticClass();
	}
	Root = CreateWidget<UDAUIRoot>(PC, Class);
	if (!Root)
	{
		return;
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
	PC->InputComponent->BindKey(EKeys::M, IE_Pressed, this, &UDAUISubsystem::ToggleMarket);
	PC->InputComponent->BindKey(EKeys::J, IE_Pressed, this, &UDAUISubsystem::ToggleBounties);
	PC->InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &UDAUISubsystem::CloseWindow);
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
