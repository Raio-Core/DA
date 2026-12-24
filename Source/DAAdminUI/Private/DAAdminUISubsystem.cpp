// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminUISubsystem.h"

#include "Blueprint/UserWidget.h"
#include "DAAdminComponent.h"
#include "DAAdminPanel.h"
#include "DAAdminSettings.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

bool UDAAdminUISubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDAAdminUISubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDAAdminUISubsystem, STATGROUP_Tickables);
}

void UDAAdminUISubsystem::Deinitialize()
{
	if (Panel)
	{
		Panel->RemoveFromParent();
		Panel = nullptr;
	}
	Super::Deinitialize();
}

APlayerController* UDAAdminUISubsystem::GetLocalController() const
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	APlayerController* PC = World->GetFirstPlayerController();
	return PC && PC->IsLocalController() ? PC : nullptr;
}

void UDAAdminUISubsystem::Tick(float DeltaTime)
{
	APlayerController* PC = GetLocalController();
	if (!PC)
	{
		return;
	}
	const UDAAdminComponent* Admin = UDAAdminComponent::FindFor(PC);
	const bool bStaff = Admin && Admin->IsStaff();

	if (bPanelOpen && !bStaff)
	{
		SetPanelOpen(false); // demoted while it was open
		return;
	}

	const FKey Key = GetDefault<UDAAdminSettings>()->PanelKey;
	if (bStaff && Key.IsValid() && PC->WasInputKeyJustPressed(Key))
	{
		SetPanelOpen(!bPanelOpen);
	}
}

void UDAAdminUISubsystem::SetPanelOpen(bool bOpen)
{
	APlayerController* PC = GetLocalController();
	if (!PC || bOpen == bPanelOpen)
	{
		return;
	}

	if (bOpen)
	{
		if (!Panel)
		{
			Panel = CreateWidget<UDAAdminPanel>(PC, UDAAdminPanel::StaticClass());
			if (!Panel)
			{
				return;
			}
			Panel->AddToViewport(/*ZOrder*/ 50);
		}
		Panel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Panel->OnShown();
		bCursorWasShown = PC->bShowMouseCursor;
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	else
	{
		if (Panel)
		{
			Panel->SetVisibility(ESlateVisibility::Collapsed);
		}
		// Hand the cursor back only if nothing else had it out before the panel opened.
		if (bCursorWasShown)
		{
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			PC->SetInputMode(Mode);
		}
		else
		{
			PC->SetInputMode(FInputModeGameOnly());
			PC->bShowMouseCursor = false;
		}
		bCursorWasShown = false;
	}
	bPanelOpen = bOpen;
}
