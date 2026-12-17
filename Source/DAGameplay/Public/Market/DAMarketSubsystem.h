// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Market/DARegionalMarket.h"
#include "DAMarketSubsystem.generated.h"

class FDAMarketAccount;

/** A trade happened in a region. Server only; listeners must not place or cancel orders from inside it. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FDAOnMarketTradeNative, FName /*RegionId*/, const FDAMarketFill& /*Fill*/);

/**
 * Holds every region's market on the server, one FDARegionalMarket per UDAMarketRegionDefinition asset.
 * The single entry point for trading: player market components and the NPC simulation both call
 * PlaceOrder, CancelOrder and Collect here with an FDAMarketAccount, so NPCs and players share one
 * economy and one set of rules.
 *
 * Exists in game worlds; does nothing on clients. Markets live in memory only for now (persistence is a follow-up).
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

	bool HasRegion(FName RegionId) const { return Markets.Contains(RegionId); }
	const FDARegionalMarket* FindMarket(FName RegionId) const { return Markets.Find(RegionId); }

	UFUNCTION(BlueprintPure, Category = "DA|Market")
	TArray<FName> GetRegionIds() const;

	// ---- Trading (server only) ----

	FDAMarketPlaceResult PlaceOrder(FName RegionId, FDAMarketAccount& Account, const FDAMarketOrderRequest& Request);
	EDAMarketResult CancelOrder(FName RegionId, const FDATraderId& Trader, int64 OrderId);
	FDAMarketCollectResult Collect(FName RegionId, FDAMarketAccount& Account);

	/** Fires after each placement, once per trade. Market components use it to deliver and notify. */
	FDAOnMarketTradeNative OnTradeExecuted;

private:
	bool IsServerWorld() const;
	void LoadRegionDefinitions();

	TMap<FName, FDARegionalMarket> Markets;
};
