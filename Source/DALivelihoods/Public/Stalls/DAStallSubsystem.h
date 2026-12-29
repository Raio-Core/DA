// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Stalls/DAStallMarket.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAStallSubsystem.generated.h"

class ADAMarketStall;
class ADAPlayerState;
class ADASettlement;
class AGameModeBase;
class APlayerController;
class APlayerState;
class UDAStallComponent;
struct FDAEconomySnapshot;

DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnStallSaleNative, const FDAStallSale& /*Sale*/);

/** Where stalls could stand around a market square, best first. Pure, for tests. */
struct DALIVELIHOODS_API FDAStallPlanner
{
	/** Up to Count spots in rings around Centre, each facing it, with Spacing between neighbours in a ring and between rings. */
	static TArray<FTransform> PlanSpots(const FVector& Centre, float SquareRadius, float Spacing, int32 Count);
};

/**
 * Runs the town market stalls on the server: who may trade and where, the clock, putting stalls up in towns, telling
 * sellers what sold, and saving. The trading rules are FDAStallMarket, and tax goes to UDATownSubsystem's treasury.
 *
 * Never created on a client. Players reach it only through UDAStallComponent and by using an ADAMarketStall.
 */
UCLASS()
class DALIVELIHOODS_API UDAStallSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAStallSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	const FDAStallMarket& GetMarket() const { return Market; }

	// ---- Stalls ----
	void RegisterStall(ADAMarketStall& Stall);
	void UnregisterStall(ADAMarketStall& Stall);
	/** The player used Stall: opens the screen on their machine. False if the market is closed or the town has none. */
	bool OpenFor(ADAPlayerState& Player, const ADAMarketStall& Stall);

	// ---- Requests, checked in full here ----
	EDAStallResult BuildViews(ADAPlayerState& Player, const FDAStallQuery& Query, FDAStallPage& OutPage, FDAStallOwnerView& OutOwnerView) const;
	FDAStallReceipt Post(ADAPlayerState& Player, FName ItemId, int32 Quantity, int64 UnitPrice, int32 Wear);
	FDAStallReceipt Buy(ADAPlayerState& Player, int64 ListingId, int32 Quantity);
	FDAStallReceipt Cancel(ADAPlayerState& Player, int64 ListingId);
	FDAStallReceipt Collect(ADAPlayerState& Player);

	/** Fires after each sale. */
	FDAOnStallSaleNative OnSale;

private:
	/** Everything about the player that has nothing to do with the goods. On Ok, OutTown is the town they stand in. */
	EDAStallResult CheckTrader(const ADAPlayerState& Player, FName& OutTown) const;
	/** False while saved listings are missing or refused, so nothing can be sold twice. */
	bool IsOpen() const;

	void RunChecks();
	void AdvanceClock();
	void PlaceStalls();
	/** Puts up what Settlement still lacks. False if the ground there is not loaded yet. */
	bool PlaceStallsIn(const ADASettlement& Settlement);
	bool FindGround(const FTransform& Spot, FTransform& OutTransform, bool& bOutGroundLoaded) const;
	void NumberStalls(FName Town);
	void RefreshKeepers(FName Town);
	void RefreshAllKeepers();

	void EnsureGoods();
	UDAStallComponent* EnsureComponent(APlayerState* PlayerState);
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);
	void HandleGatherSupply(FDAEconomySnapshot& Snapshot) const;
	/** Adds the stall books and town treasuries to the economy watch's reconciliation. */
	void HandleGatherHoldings(TMap<FName, int64>& Holdings) const;
	/** One line on the screen of the player trading as Trader, if they are online. */
	void Notify(const FDATraderId& Trader, const FText& Text, bool bBad) const;
	FText ItemName(FName ItemId) const;

	FDAStallMarket Market;
	FDAStallGoods Goods;
	TArray<TWeakObjectPtr<ADAMarketStall>> Stalls;
	/** Towns that have had their stalls put up this session. */
	TSet<FName> PlacedTowns;
	bool bGoodsBuilt = false;
	/** The saved market could not be read. It is kept as it was and trading stays shut. */
	bool bSaveRefused = false;
	double LastWorldHours = -1.0;
	FTimerHandle CheckTimer;
	FDelegateHandle PostLoginHandle;
	FDelegateHandle SupplyHandle;
	FDelegateHandle HoldingsHandle;
};
