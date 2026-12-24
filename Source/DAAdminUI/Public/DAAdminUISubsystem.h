// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAAdminUISubsystem.generated.h"

class UDAAdminPanel;

/**
 * Opens the admin panel for staff with the panel key (F10 by default, Project Settings > DarkAge Admin > Panel).
 * Ordinary players pressing the key get nothing. Runs only where there is a local player.
 */
UCLASS()
class DAADMINUI_API UDAAdminUISubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

	void SetPanelOpen(bool bOpen);
	bool IsPanelOpen() const { return bPanelOpen; }

private:
	APlayerController* GetLocalController() const;

	UPROPERTY(Transient)
	TObjectPtr<UDAAdminPanel> Panel;

	bool bPanelOpen = false;
	/** The cursor was already out (inventory, dialogue) when the panel opened, so closing the panel keeps it. */
	bool bCursorWasShown = false;
};
