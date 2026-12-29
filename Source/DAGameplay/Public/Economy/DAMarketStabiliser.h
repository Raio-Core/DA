// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAMarketStabiliser.generated.h"

/**
 * Designer options for the market stabilisers. Both act on the market as a whole and the same way for every trader:
 * neither ever gives one player a different price from another.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketStabiliserRules
{
	GENERATED_BODY()

	// ---- Fee controller: market fees lean against inflation and deflation ----

	/** Scale every region's listing fee and sales tax to steer how fast the coin supply grows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fee controller")
	bool bFeeControllerEnabled = true;

	/** Coin supply growth per real day the controller aims for (0.003 = 0.3% a day). Growth above it raises fees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fee controller", meta = (ClampMin = "-0.1", ClampMax = "0.1"))
	float TargetDailyGrowth = 0.003f;

	/** How hard the controller answers a gap between real and target growth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fee controller", meta = (ClampMin = "0.0"))
	float Gain = 40.f;

	/** Fees never go below this share or above this multiple of what each region's data sets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fee controller", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinFeeScale = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fee controller", meta = (ClampMin = "1.0", ClampMax = "10.0"))
	float MaxFeeScale = 2.f;

	/** Largest change of the scale at one adjustment, so traders see fees drift, never jump. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fee controller", meta = (ClampMin = "0.001", ClampMax = "1.0"))
	float MaxStepPerAdjustment = 0.05f;

	/** Supply under which the controller holds still: too little coin to read growth from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fee controller", meta = (ClampMin = "0"))
	int64 MinSupplyToAct = 10000;

	// ---- Caravans: NPC traders who carry goods from cheap regions to dear ones ----

	/** Caravans buy where an item is cheap and sell where it is dear, narrowing gaps between regions over time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Caravans")
	bool bCaravansEnabled = true;

	/** Coin the caravan guild starts with, once, on a world that has never had caravans. A named faucet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Caravans", meta = (ClampMin = "0"))
	int64 SeedCoins = 20000;

	/** What hauling one unit costs, for judging a trip: a flat part and a share of the buying price. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Caravans", meta = (ClampMin = "0.0"))
	float HaulCostPerUnit = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Caravans", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HaulCostShare = 0.1f;

	/**
	 * A trip must clear this share of its buying cost after haulage. High on purpose: caravans take only gaps players
	 * have left alone, so hauling stays worth a player's while.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Caravans", meta = (ClampMin = "0.0"))
	float MinMarginShare = 0.25f;

	/** Most units in one trip, and the most of its purse a single trip may spend. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Caravans", meta = (ClampMin = "1"))
	int32 MaxUnitsPerTrip = 40;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Caravans", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float MaxPurseSharePerTrip = 0.2f;

	/** Most trips set out in one round. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Caravans", meta = (ClampMin = "0"))
	int32 MaxTripsPerRound = 3;

	/** Most trips on the road at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Caravans", meta = (ClampMin = "1"))
	int32 MaxTripsOnRoad = 12;

	/** Real seconds a trip takes between any two regions. Goods on the road can be bought by nobody. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Caravans", meta = (ClampMin = "10.0", Units = "s"))
	float TravelSeconds = 1800.f;
};

/** The top of one item's book in one region, as the caravan planner reads it. */
struct DAGAMEPLAY_API FDAMarketQuote
{
	FName Region;
	FName ItemId;
	/** 0 = nobody buying / selling. */
	int64 BestBid = 0;
	int64 BidQuantity = 0;
	int64 BestAsk = 0;
	int64 AskQuantity = 0;
};

/** A trip the planner proposes: buy up to Quantity at From for at most BuyLimit each, sell at To for at least SellLimit. */
struct DAGAMEPLAY_API FDACaravanPlan
{
	FName ItemId;
	FName From;
	FName To;
	int32 Quantity = 0;
	int64 BuyLimit = 0;
	int64 SellLimit = 0;
	/** Expected coin after haulage, for ranking. */
	int64 ExpectedMargin = 0;
};

/** Goods a caravan is carrying, or has carried and is waiting to sell. */
struct DAGAMEPLAY_API FDACaravanCargo
{
	FName ItemId;
	int32 Count = 0;
	FName To;
	/** Seconds on the economy clock when it arrives. */
	double ArriveAt = 0.0;
	/** Never sold below this. */
	int64 SellLimit = 0;
};

/** The caravan guild's purse and what is on the road. Saved with the economy watch. */
struct DAGAMEPLAY_API FDACaravanState
{
	bool bSeeded = false;
	int64 Purse = 0;
	TArray<FDACaravanCargo> OnRoad;
	/** Goods arrived or bought and not yet on a book or the road, by item. Normally empty between rounds. */
	TMap<FName, int64> Stock;

	int64 CountStock(FName ItemId) const { const int64* N = Stock.Find(ItemId); return N ? *N : 0; }
};

/** Pure planning for the stabilisers. UDAEconomySubsystem applies what they decide. */
struct DAGAMEPLAY_API FDAMarketStabiliser
{
	/**
	 * The next fee scale. NetFlowPerDay is coin made minus coin destroyed per real day (from the journal), Supply the
	 * coin the economy holds. Moves CurrentScale toward the scale that would bring growth to the target, by at most
	 * MaxStepPerAdjustment, inside MinFeeScale..MaxFeeScale. Returns CurrentScale unchanged when disabled or Supply is low.
	 */
	static float NextFeeScale(float CurrentScale, double NetFlowPerDay, int64 Supply, const FDAMarketStabiliserRules& Rules);

	/** A base basis-point fee scaled and clamped to 0..10000. */
	static int32 ScaleBasisPoints(int32 BaseBasisPoints, float Scale);

	/**
	 * The best trips for this round from Quotes, given the purse and how many trips are already on the road. Greedy by
	 * expected margin, one trip per item and pair of regions, never more than MaxTripsPerRound.
	 */
	static void PlanCaravans(TConstArrayView<FDAMarketQuote> Quotes, int64 Purse, int32 TripsOnRoad, const FDAMarketStabiliserRules& Rules,
		TArray<FDACaravanPlan>& OutPlans);

	/** Haul cost of one unit bought at UnitPrice. */
	static double HaulCost(int64 UnitPrice, const FDAMarketStabiliserRules& Rules);
};
