// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Market/DARegionalMarket.h"
#include "DAMarketSubsystem.generated.h"

class FDAMarketAccount;
struct FDAMarketSaveRecord;

/** A trade happened in a region. Server only; listeners must not place or cancel orders from inside it. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FDAOnMarketTradeNative, FName /*RegionId*/, const FDAMarketFill& /*Fill*/);

/**
 * Holds every region's market on the server, one FDARegionalMarket per UDAMarketRegionDefinition asset.
 * The single entry point for trading: player market components and the NPC simulation both call
 * PlaceOrder, CancelOrder and Collect here with an FDAMarketAccount, so NPCs and players share one
 * economy and one set of rules.
 *
 * Exists in game worlds; does nothing on clients.
 *
 * Saving: UDAPersistenceSubsystem holds every region closed (HoldTradingUntilLoaded) until it has loaded the
 * saved orders and checked them, then opens each region that passed. A closed region refuses every trade
 * with MarketClosed. Without persistence, regions open as soon as they are registered.
 */
UCLASS()
class DAGAMEPLAY_API UDAMarketSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The world's market subsystem on the server, or null on clients and in worlds without one. */
	static UDAMarketSubsystem* GetServer(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Server only: makes (or retunes) a region's market from code. Region assets are loaded automatically. */
	FDARegionalMarket& RegisterRegion(FName RegionId, const FDAMarketTuning& Tuning);

	/** Server only: registers every DAMarketRegion asset once. Safe to call again; later calls do nothing. */
	void EnsureRegionsRegistered();

	bool HasRegion(FName RegionId) const { return Markets.Contains(RegionId); }
	const FDARegionalMarket* FindMarket(FName RegionId) const { return Markets.Find(RegionId); }

	UFUNCTION(BlueprintPure, Category = "DA|Market")
	TArray<FName> GetRegionIds() const;

	// ---- Opening and saving (server only, used by UDAPersistenceSubsystem) ----

	/** Regions registered from now on start closed, until OpenRegion. Call before the world begins play. */
	void HoldTradingUntilLoaded() { bHoldNewRegionsClosed = true; }

	/** Stops holding: regions registered after this open at once. Regions already closed stay closed. */
	void StopHoldingNewRegions() { bHoldNewRegionsClosed = false; }

	bool IsRegionOpen(FName RegionId) const { return OpenRegions.Contains(RegionId); }
	void OpenRegion(FName RegionId);

	/**
	 * Replaces a closed region's market with the saved one, after FDARegionalMarket::ImportSaveRecord's checks
	 * (structure, book order and the conservation ledger). Refused for an open or unknown region, or a region
	 * that has traded. Does not open the region. On failure nothing changes.
	 */
	bool ImportRegion(const FDAMarketSaveRecord& Record, FString* OutError = nullptr);

	/** Fills Record with the region's market, leaving out anything owned by an ID that must not be saved. */
	bool ExportRegion(FName RegionId, FDAMarketSaveRecord& Record, int32* OutSkippedOrders = nullptr, int32* OutSkippedClaims = nullptr) const;

	// ---- Trading (server only) ----

	FDAMarketPlaceResult PlaceOrder(FName RegionId, FDAMarketAccount& Account, const FDAMarketOrderRequest& Request);
	EDAMarketResult CancelOrder(FName RegionId, const FDATraderId& Trader, int64 OrderId);
	FDAMarketCollectResult Collect(FName RegionId, FDAMarketAccount& Account);

	/** Fires after each placement, once per trade. Market components use it to deliver and notify. */
	FDAOnMarketTradeNative OnTradeExecuted;

private:
	bool IsServerWorld() const;
	void LoadRegionDefinitions();
	/** Posts a placement's or collect's journal legs: the account's side (unless a wallet posted it), the books, fees. */
	void PostMarketLegs(const FDAMarketAccount& Account, int64 CoinDelta, FName ItemId, int64 ItemDelta, int64 FeesDelta);

	TMap<FName, FDARegionalMarket> Markets;

	/** Regions that accept trades. */
	TSet<FName> OpenRegions;

	bool bHoldNewRegionsClosed = false;
	bool bRegionsRegistered = false;
};
