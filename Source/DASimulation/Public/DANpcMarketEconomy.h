// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcMarketEconomy.generated.h"

struct FDAMarketItemSummary;

/**
 * Caps on what all NPCs together may do in one region's market per sim day, so the simulation can't flood a
 * market with goods or drain it of goods and coin. Server config (UDASimulationSettings). 0 = no cap.
 * Counted as committed: placing an order adds, cancelling it gives the remainder back, so repricing never eats
 * the allowance.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcMarketLimits
{
	GENERATED_BODY()

	/** Coin all NPCs in a region may put into buy orders per sim day. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Market", meta = (ClampMin = "0", UIMin = "0"))
	int64 MaxCoinsPerRegionPerDay = 0;

	/** Units of one item all NPCs in a region may list for sale per sim day. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Market", meta = (ClampMin = "0", UIMin = "0"))
	int32 MaxUnitsListedPerItemPerDay = 0;

	/** Units of one item all NPCs in a region may bid for per sim day. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC Market", meta = (ClampMin = "0", UIMin = "0"))
	int32 MaxUnitsBidPerItemPerDay = 0;

	/** The shipped server defaults: a few hundred units per item and a modest coin flow per region per sim day. */
	static FDANpcMarketLimits Defaults()
	{
		FDANpcMarketLimits Limits;
		Limits.MaxCoinsPerRegionPerDay = 20000;
		Limits.MaxUnitsListedPerItemPerDay = 200;
		Limits.MaxUnitsBidPerItemPerDay = 200;
		return Limits;
	}
};

/** What NPCs remember of one item's price in one region: a smoothed price of recent trades. */
struct FDANpcItemPriceMemory
{
	/** Each new last-trade price moves this a quarter of the way. 0 = no trade seen yet. */
	int64 Smoothed = 0;
	/** The book's lifetime traded quantity when last looked at, so the same trade is never counted twice. */
	int64 SeenTradedQuantity = 0;
};

/**
 * NPC bookkeeping for one region's market: today's committed totals (for FDANpcMarketLimits) and the price memory.
 * Plain data, held per region by UDANpcSimulationSubsystem. Not saved: after a restart the day's counters start at
 * zero and prices are learned again from the books, which only makes NPCs more cautious for a day.
 */
struct DASIMULATION_API FDANpcRegionTradeState
{
	static constexpr double SimSecondsPerDay = 24.0 * 3600.0;

	/** Sim day the counters below belong to. -1 = never used. */
	int64 DayIndex = -1;
	int64 CoinsCommitted = 0;
	TMap<FName, int32> UnitsListed;
	TMap<FName, int32> UnitsBid;
	TMap<FName, FDANpcItemPriceMemory> Prices;

	/** Clears the day's counters when SimTimeSeconds is in a later sim day. Prices are kept. */
	void BeginVisit(double SimTimeSeconds);

	/** Folds any trade the book reports since the last look into the price memory. Returns the smoothed price (0 = none yet). */
	int64 ObservePrice(FName ItemId, const FDAMarketItemSummary& Summary);

	/** The remembered price, 0 if none. */
	int64 GetSmoothedPrice(FName ItemId) const;

	/** How much of a cap is left (MAX when Cap is 0). Never negative. */
	static int64 Remaining(int64 Cap, int64 Used) { return Cap <= 0 ? MAX_int64 : FMath::Max<int64>(0, Cap - Used); }
};

/** What a market visit may read and write besides the NPC and the market. All optional. */
struct FDANpcVisitOptions
{
	/** The home region's NPC bookkeeping. Null = no regional caps and no price memory (the book's last trade is used). */
	FDANpcRegionTradeState* Region = nullptr;
	/** Null = no regional caps. */
	const FDANpcMarketLimits* Limits = nullptr;
	/** Sim time of the visit, for the region's day counters. */
	double SimTimeSeconds = 0.0;
};
