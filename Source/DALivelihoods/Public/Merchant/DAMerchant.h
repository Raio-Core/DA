// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/DAInteractable.h"
#include "Merchant/DAMerchantTypes.h"
#include "Merchant/DAShopperComponent.h"
#include "DAMerchant.generated.h"

class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDAOnMerchantStockChanged);

/**
 * A trader's stall in the first playable loop: buys what players gather and craft, sells tools and food. Place one in
 * the level (or a Blueprint of it with a mesh) and leave Lines empty for the starter list, or fill Lines yourself.
 *
 * Server-owned: shelves and purse change only through UDAShopperComponent requests and the slow restock and income
 * on the world clock (FDAMerchantLogic has every rule). Shelves and purse replicate to everyone near the stall so the
 * window can show them; they are public prices, not secrets. Saved in the world checkpoint (UDALoopSubsystem).
 *
 * A stand-in for the NPC shopkeepers on the paused feature/shopkeepers-escorts branch, which follow the same rules.
 */
UCLASS(Blueprintable)
class DALIVELIHOODS_API ADAMerchant : public AActor, public IDAInteractable, public IDAMerchantTrader
{
	GENERATED_BODY()

public:
	ADAMerchant();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The shelves as this machine sees them (authoritative on the server, replicated on clients). */
	const TArray<FDAMerchantLine>& GetLines() const { return ReplicatedLines; }

	UFUNCTION(BlueprintPure, Category = "Merchant")
	TArray<FDAMerchantLine> GetLinesCopy() const { return ReplicatedLines; }

	/** Coin the merchant can pay out right now. */
	UFUNCTION(BlueprintPure, Category = "Merchant")
	int64 GetPurseCoins() const { return ReplicatedCoins; }

	UFUNCTION(BlueprintPure, Category = "Merchant")
	FText GetMerchantName() const;

	/** Stable key for saving: the merchant's path in its level. */
	FString GetSaveKey() const;

	/** Server: the current state, for saving. */
	const FDAMerchantState& GetServerState() const { return State; }

	/** Server: replace stock and purse with a saved state (prices and limits stay as placed). */
	void ApplySavedState(const FDAMerchantState& Saved);

	/** Fires on the server and on clients when shelves or purse change. */
	UPROPERTY(BlueprintAssignable, Category = "Merchant")
	FDAOnMerchantStockChanged OnStockChanged;

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return InteractionRange; }
	virtual void OnInteractLocal(APawn* Interactor) override;

	// IDAMerchantTrader
	virtual FText GetTraderName() const override { return GetMerchantName(); }
	virtual TArray<FDAMerchantLine> GetTraderLines() const override { return ReplicatedLines; }
	virtual int64 GetTraderCoins() const override { return ReplicatedCoins; }
	virtual int32 GetTraderMaxUnitsPerTrade() const override { return PurseRules.MaxUnitsPerTrade; }
	virtual EDAMerchantResult ServerPlayerBuys(ADAPlayerState& Player, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, const FGuid& Copy, int64& OutTotal) override;
	virtual EDAMerchantResult ServerPlayerSells(ADAPlayerState& Player, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, const FGuid& Copy, int64& OutTotal) override;
	virtual float GetServerTradeRange() const override { return ServerTradeRange; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Merchant")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Shown in the prompt and the window title. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant")
	FText DisplayName;

	/** What this merchant deals in. Empty uses the starter list (FDAMerchantPresets::MakeGeneralStore). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant")
	TArray<FDAMerchantLine> Lines;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant")
	FDAMerchantPurseRules PurseRules;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "50.0", Units = "cm"))
	float InteractionRange = 250.f;

	/** How close the server requires the body to be. A little above InteractionRange. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "50.0", Units = "cm"))
	float ServerTradeRange = 400.f;

	/** Real seconds between restock and income passes. The amounts are in world hours; this is only how often. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Merchant", meta = (ClampMin = "1.0", Units = "s"))
	float RestockCheckSeconds = 10.f;

private:
	UFUNCTION()
	void OnRep_Shop();

	/** Server: commit a changed state and push it to clients. */
	void CommitState(FDAMerchantState&& Updated);

	/** Server: restock and income for the world time since the last pass. */
	void AdvanceServerTime();

	/** Both trade directions, all or nothing over the player's bag and purse. */
	EDAMerchantResult ServerTrade(ADAPlayerState& Player, int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, bool bPlayerBuys, const FGuid& Copy, int64& OutTotal);

	UPROPERTY(ReplicatedUsing = OnRep_Shop)
	TArray<FDAMerchantLine> ReplicatedLines;

	UPROPERTY(ReplicatedUsing = OnRep_Shop)
	int64 ReplicatedCoins = 0;

	/** Authoritative, server only. */
	FDAMerchantState State;
	double LastWorldHours = -1.0;
	FTimerHandle RestockTimer;
};

/** Starter stock, so a merchant placed with no lines makes the loop work. Numbers are first-pass tuning. */
struct DALIVELIHOODS_API FDAMerchantPresets
{
	/**
	 * A village general store: buys gathered and worked goods (logs, stone, ore, herbs, planks, ingots, hides, leather)
	 * and the simple gear players forge, and sells the tools that open the loop (axe, pickaxe, dagger), food and arrows.
	 */
	static TArray<FDAMerchantLine> MakeGeneralStore();
};
