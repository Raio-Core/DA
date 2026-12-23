// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Journal/DAUIJournalSubsystem.h"

#include "Components/InputComponent.h"
#include "DAUISubsystem.h"
#include "Discovery/DADiscoveryComponent.h"
#include "Discovery/DADiscoveryLogic.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"
#include "Journal/DAUIDiscoveryBanner.h"
#include "Journal/DAUIJournalLogic.h"
#include "Journal/DAUIJournalSettings.h"
#include "Journal/DAUIJournalWindow.h"
#include "Loop/DAUILoopSubsystem.h"

bool UDAUIJournalSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return Super::ShouldCreateSubsystem(Outer) && !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

bool UDAUIJournalSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDAUIJournalSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDAUIJournalSubsystem, STATGROUP_Tickables);
}

void UDAUIJournalSubsystem::Deinitialize()
{
	ReleaseInput(false);
	BindPlayer(nullptr);
	RemoveWidgets();
	Super::Deinitialize();
}

void UDAUIJournalSubsystem::RemoveWidgets()
{
	if (Window)
	{
		Window->RemoveFromParent();
		Window = nullptr;
	}
	if (Banner)
	{
		Banner->RemoveFromParent();
		Banner = nullptr;
	}
}

bool UDAUIJournalSubsystem::IsWindowOpen() const
{
	return Window && Window->IsShown();
}

void UDAUIJournalSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	if (BoundController.Get() != PC)
	{
		// New controller (travel): start over with widgets and keys owned by it.
		ReleaseInput(false);
		BindPlayer(nullptr);
		RemoveWidgets();
		WindowInput = nullptr;
		bKeyBound = false;
		BoundController = PC;
	}
	if (!bKeyBound && PC->InputComponent)
	{
		bKeyBound = true;
		const FKey Key = GetDefault<UDAUIJournalSettings>()->JournalKey;
		if (Key.IsValid())
		{
			PC->InputComponent->BindKey(Key, IE_Pressed, this, &UDAUIJournalSubsystem::HandleToggleKey);
		}
	}
	// The server adds the journal to the player state at login, so it can arrive after everything else.
	if (!BoundJournal.IsValid() && PC->PlayerState)
	{
		BindPlayer(PC->PlayerState->FindComponentByClass<UDADiscoveryComponent>());
	}

	const UDAUISubsystem* MainUI = GetWorld()->GetSubsystem<UDAUISubsystem>();
	if (IsWindowOpen() && MainUI && MainUI->IsWindowOpen())
	{
		Window->Hide();
		ReleaseInput(false); // The main window owns the mouse now.
	}
	else if (bInputTaken && !IsWindowOpen())
	{
		ReleaseInput(true); // The window's own Close button hid it.
	}
}

void UDAUIJournalSubsystem::BindPlayer(UDADiscoveryComponent* NewJournal)
{
	if (UDADiscoveryComponent* Old = BoundJournal.Get())
	{
		Old->OnJournalChanged.RemoveDynamic(this, &UDAUIJournalSubsystem::HandleJournalChanged);
		Old->OnNotice.RemoveDynamic(this, &UDAUIJournalSubsystem::HandleNotice);
	}
	BoundJournal = NewJournal;
	if (NewJournal)
	{
		NewJournal->OnJournalChanged.AddUniqueDynamic(this, &UDAUIJournalSubsystem::HandleJournalChanged);
		NewJournal->OnNotice.AddUniqueDynamic(this, &UDAUIJournalSubsystem::HandleNotice);
	}
}

void UDAUIJournalSubsystem::HandleToggleKey()
{
	if (IsWindowOpen())
	{
		CloseWindow();
	}
	else
	{
		OpenWindow(NAME_None);
	}
}

void UDAUIJournalSubsystem::OpenWindow(FName PlaceId)
{
	APlayerController* PC = BoundController.Get();
	const UDAUISubsystem* MainUI = GetWorld()->GetSubsystem<UDAUISubsystem>();
	const UDAUILoopSubsystem* LoopUI = GetWorld()->GetSubsystem<UDAUILoopSubsystem>();
	if (!PC || !BoundJournal.IsValid() || (MainUI && MainUI->IsWindowOpen()) || (LoopUI && LoopUI->IsWindowOpen()))
	{
		return; // One window at a time; whatever is open wins.
	}
	if (!Window)
	{
		Window = CreateWidget<UDAUIJournalWindow>(PC, UDAUIJournalWindow::StaticClass());
		if (!Window)
		{
			return;
		}
		Window->AddToViewport(46);
	}
	Window->ShowFor(BoundJournal.Get(), PlaceId);
	if (!bInputTaken)
	{
		bInputTaken = true;
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
		if (!WindowInput)
		{
			WindowInput = NewObject<UInputComponent>(PC, TEXT("DAJournalWindowInput"));
			WindowInput->BindKey(EKeys::Escape, IE_Pressed, this, &UDAUIJournalSubsystem::CloseWindow);
		}
		PC->PushInputComponent(WindowInput);
	}
}

void UDAUIJournalSubsystem::CloseWindow()
{
	if (Window)
	{
		Window->Hide();
	}
	ReleaseInput(true);
}

void UDAUIJournalSubsystem::ReleaseInput(bool bRestoreGameInput)
{
	if (!bInputTaken)
	{
		return;
	}
	bInputTaken = false;
	APlayerController* PC = BoundController.Get();
	if (!PC)
	{
		return;
	}
	if (WindowInput)
	{
		PC->PopInputComponent(WindowInput);
	}
	if (bRestoreGameInput)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}

void UDAUIJournalSubsystem::HandleJournalChanged()
{
	if (Window)
	{
		Window->MarkDirty();
	}
}

void UDAUIJournalSubsystem::HandleNotice(EDADiscoveryNotice Notice, FName Id, int32 Count)
{
	if (Notice == EDADiscoveryNotice::OpenJournal)
	{
		OpenWindow(Id);
		return;
	}
	APlayerController* PC = BoundController.Get();
	if (!Banner && PC)
	{
		Banner = CreateWidget<UDAUIDiscoveryBanner>(PC, UDAUIDiscoveryBanner::StaticClass());
		if (Banner)
		{
			Banner->AddToViewport(16);
			Banner->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
	if (Banner)
	{
		Banner->Enqueue(DAUIJournalLogic::MakeBanner(FDADiscoveryCatalog::Get(), Notice, Id, Count));
	}
}
