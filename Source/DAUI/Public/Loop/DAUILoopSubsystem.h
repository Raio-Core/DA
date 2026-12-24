// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Crafting/DACraftQuality.h"
#include "Interaction/DAServerInteraction.h"
#include "Items/DAItemTypes.h"
#include "Items/DARepair.h"
#include "Loot/DALootRules.h"
#include "Merchant/DAShopperComponent.h"
#include "Loop/DAUILoopWindow.h"
#include "DAUILoopSubsystem.generated.h"

class ADAPlayerState;
class APawn;
class APlayerController;
class UDAUILoopFeed;
class UInputComponent;

/**
 * The local player's side of the first playable loop. Opens the loop window when a crafting station, merchant or set
 * of remains is used (FDALoopClientEvents), closes it when the player walks off, dies or opens the main window, and
 * keeps the feed going: items gained and lost, coin, craft progress, and the server's answers.
 *
 * Read-only towards the game: everything it shows comes from replicated state and the components' events.
 * Never runs on a dedicated server. Leaves UDAUISubsystem (E prompt, I/B/M/J) untouched.
 */
UCLASS()
class DAUI_API UDAUILoopSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	bool IsWindowOpen() const;
	void CloseWindow();

private:
	void HandleOpen(AActor* Target, APawn* Interactor, EDAUILoopMode Mode);
	void Open(AActor* Target, EDAUILoopMode Mode);
	void EnsureWidgets(APlayerController* PC);
	void BindPlayer(ADAPlayerState* PS);
	void UnbindPlayer();
	void ReleaseInput(bool bRestoreGameInput);
	void Feed(const FText& Text, bool bBad = false);

	UFUNCTION() void HandleSlotChanged(int32 SlotIndex);
	UFUNCTION() void HandleInventoryRejected(EDAInventoryResult Reason);
	UFUNCTION() void HandleCraftStarted(FName RecipeId, float Seconds);
	UFUNCTION() void HandleCraftFinished(FName RecipeId, EDAInventoryResult Result);
	UFUNCTION() void HandleRepairStarted(int32 EquipSlot, float Seconds);
	UFUNCTION() void HandleRepairFinished(int32 EquipSlot, EDARepairResult Result);
	UFUNCTION() void HandleRepairRejected(int32 EquipSlot, EDARepairResult Reason);
	UFUNCTION() void HandleCraftQualityRolled(FName RecipeId, const FDACraftQualityRoll& Roll);
	UFUNCTION() void HandleCoinsChanged(int64 NewCoins);
	UFUNCTION() void HandleInteractResult(AActor* Target, EDAInteractResult Result);
	UFUNCTION() void HandleInteractNotice(const FText& Text, bool bBad);
	UFUNCTION() void HandleTrade(const FDAMerchantTradeReport& Report);
	UFUNCTION() void HandleLootRejected(EDALootResult Reason);

	UPROPERTY(Transient) TObjectPtr<UDAUILoopWindow> Window;
	UPROPERTY(Transient) TObjectPtr<UDAUILoopFeed> FeedWidget;
	UPROPERTY(Transient) TObjectPtr<UInputComponent> WindowInput;

	TWeakObjectPtr<APlayerController> BoundController;
	TWeakObjectPtr<ADAPlayerState> BoundPlayer;
	bool bInputTaken = false;

	TMap<FName, int32> LastCounts;
	bool bCountsDirty = false;
	/** Bag changes in the first moments after binding are the initial replication, not news. */
	float QuietSeconds = 0.f;
	int64 LastCoins = -1;
	bool bWasDead = false;

	FDelegateHandle OpenStationHandle;
	FDelegateHandle OpenMerchantHandle;
	FDelegateHandle OpenLootHandle;
	FDelegateHandle OpenBankHandle;
};
