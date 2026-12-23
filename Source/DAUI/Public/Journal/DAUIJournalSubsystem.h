// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Discovery/DADiscoveryTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAUIJournalSubsystem.generated.h"

class APlayerController;
class UDADiscoveryComponent;
class UDAUIDiscoveryBanner;
class UDAUIJournalWindow;
class UInputComponent;

/**
 * The local player's side of exploring: the journal window (K, Project Settings > DarkAge UI - Journal) and the
 * banner when something is found or learned. Read-only towards the game. Never runs on a dedicated server.
 */
UCLASS()
class DAUI_API UDAUIJournalSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	UFUNCTION(BlueprintPure, Category = "DA|UI")
	bool IsWindowOpen() const;

	/** Opens the journal, on the given place if the player knows it. */
	UFUNCTION(BlueprintCallable, Category = "DA|UI")
	void OpenWindow(FName PlaceId);

	UFUNCTION(BlueprintCallable, Category = "DA|UI")
	void CloseWindow();

private:
	void HandleToggleKey();
	void BindPlayer(UDADiscoveryComponent* NewJournal);
	void RemoveWidgets();
	void ReleaseInput(bool bRestoreGameInput);

	UFUNCTION() void HandleJournalChanged();
	UFUNCTION() void HandleNotice(EDADiscoveryNotice Notice, FName Id, int32 Count);

	UPROPERTY(Transient) TObjectPtr<UDAUIJournalWindow> Window;
	UPROPERTY(Transient) TObjectPtr<UDAUIDiscoveryBanner> Banner;
	UPROPERTY(Transient) TObjectPtr<UInputComponent> WindowInput;

	TWeakObjectPtr<APlayerController> BoundController;
	TWeakObjectPtr<UDADiscoveryComponent> BoundJournal;
	bool bKeyBound = false;
	bool bInputTaken = false;
};
