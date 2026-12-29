// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Economy/DAEconomyAudit.h"
#include "DATradeWatch.generated.h"

/** How the trade watch weighs what it sees. Every score is a smooth curve over several things at once. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDATradeWatchRules
{
	GENERATED_BODY()

	/** How long what a pair or trader did keeps counting: it halves every this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trade watch", meta = (ClampMin = "60.0", Units = "s"))
	float HalfLifeSeconds = 6.f * 3600.f;

	/** How far one trade may move a market's fair price, as a share of it. Keeps a few odd trades from steering it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fair price", meta = (ClampMin = "0.001", ClampMax = "1.0"))
	float FairPriceMaxStep = 0.08f;

	/** How much one typical trade moves the fair price toward its price (before the step cap), 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fair price", meta = (ClampMin = "0.001", ClampMax = "1.0"))
	float FairPriceLearnRate = 0.15f;

	/** Trades this far off the fair price count as off-market, smoothly: about 63% at this share. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pairs", meta = (ClampMin = "0.01"))
	float OffMarketScale = 0.25f;

	/** Value given away (coin, at the fair price) at which a gift counts as about 63% large. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pairs", meta = (ClampMin = "1.0"))
	float GiftScaleCoins = 500.f;

	/** Trades between the same two at which repetition counts as about 63%. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pairs", meta = (ClampMin = "0.5"))
	float RepeatScale = 4.f;

	/** Weights of the off-market pair score: how far off, how much given, how often, how one-sided, how alt-like. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pairs|Weights")
	float WeightDepth = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pairs|Weights")
	float WeightGift = 2.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pairs|Weights")
	float WeightRepeat = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pairs|Weights")
	float WeightOneSided = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pairs|Weights")
	float WeightAlt = 1.5f;

	/** Weights of the wash score: how evenly goods went both ways, how often, and how little value changed hands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wash|Weights")
	float WeightWashBalance = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wash|Weights")
	float WeightWashRepeat = 2.f;

	/** Weights of the funnel score: value received, from how many givers, and how alt-like they are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Funnel|Weights")
	float WeightFunnelGift = 2.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Funnel|Weights")
	float WeightFunnelGivers = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Funnel|Weights")
	float WeightFunnelAlt = 2.f;

	/** Givers at which "many givers" counts as about 63%. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Funnel", meta = (ClampMin = "1.0"))
	float GiverScale = 4.f;

	/** Weights of the manipulation score: share of the market's volume and how hard the trader pushes its price one way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation|Weights")
	float WeightShare = 2.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation|Weights")
	float WeightPush = 3.5f;

	/** Market volume (units, decayed) under which manipulation is not judged at all: too thin to tell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Manipulation", meta = (ClampMin = "1.0"))
	float MinMarketVolume = 20.f;

	/** Every score is 1 / (1 + e^-(Steepness * (sum - Midpoint))). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve", meta = (ClampMin = "0.1"))
	float Steepness = 1.6f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve")
	float Midpoint = 4.f;

	/** Scores under this are not reported to the auditor at all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ReportFloor = 0.25f;

	/** An account younger than this many hours of play looks alt-like, smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Accounts", meta = (ClampMin = "0.1"))
	float AltPlayHoursScale = 10.f;

	/** Most pairs and traders tracked. The least active go first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "64"))
	int32 MaxPairs = 20000;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "64"))
	int32 MaxMarkets = 20000;
};

/** One trade between two traders, as the watch sees it. */
struct DAGAMEPLAY_API FDATradeObservation
{
	double Time = 0.0;
	/** Region or town. */
	FName Venue;
	FName ItemId;
	FName Buyer;
	FName Seller;
	int32 Quantity = 0;
	int64 UnitPrice = 0;
	/** Hours of play of each side, if known (< 0 = unknown). Low play counts toward looking like an alt. */
	float BuyerPlayHours = -1.f;
	float SellerPlayHours = -1.f;
};

/** What the watch knows about two traders, decayed over time. A and B are ordered by name. */
USTRUCT()
struct DAGAMEPLAY_API FDATradePairStats
{
	GENERATED_BODY()

	UPROPERTY() FName A;
	UPROPERTY() FName B;
	/** Value (coin at the fair price) that went to A beyond what A paid, and the same for B. */
	UPROPERTY() double GiftToA = 0.0;
	UPROPERTY() double GiftToB = 0.0;
	/** Value traded at the fair price. */
	UPROPERTY() double Gross = 0.0;
	/** Gross-weighted sum of how far off the fair price each trade was (share of it). */
	UPROPERTY() double DepthWeighted = 0.0;
	UPROPERTY() double Trades = 0.0;
	/** Units of each item that went A -> B and B -> A (decayed), for telling goods washed back and forth. */
	UPROPERTY() TMap<FName, double> UnitsToB;
	UPROPERTY() TMap<FName, double> UnitsToA;
	/** The lower of the two sides' play hours seen (< 0 = unknown). */
	UPROPERTY() float MinPlayHoursA = -1.f;
	UPROPERTY() float MinPlayHoursB = -1.f;
	UPROPERTY() double LastTime = 0.0;
};

/** One market's fair price and who trades in it, decayed. */
USTRUCT()
struct DAGAMEPLAY_API FDATradeMarketStats
{
	GENERATED_BODY()

	UPROPERTY() FName Venue;
	UPROPERTY() FName ItemId;
	/** Volume-weighted, step-capped running price. 0 until the first trade. */
	UPROPERTY() double FairPrice = 0.0;
	/** Decayed units traded. */
	UPROPERTY() double Volume = 0.0;
	/** Decayed typical trade size, for weighting how much one trade moves the fair price. */
	UPROPERTY() double TypicalTrade = 0.0;
	/** Per trader: decayed units, and decayed signed push ((price - fair) / fair x units). */
	UPROPERTY() TMap<FName, double> UnitsBy;
	UPROPERTY() TMap<FName, double> PushBy;
	/** Per trader: decayed sum of how far the trades they took part in moved the fair price (share of it, signed). */
	UPROPERTY() TMap<FName, double> ImpactBy;
	UPROPERTY() double LastTime = 0.0;
};

/**
 * Watches trades between traders for patterns that move value around the fair economy: friends selling to each other
 * far below market, goods washed back and forth, value funnelled to one account from new ones, one trader pushing a
 * thin market around. It never blocks a trade: it scores, and its findings go to the auditor's flags for people.
 *
 * Every price here is judged against the watch's own fair price for the market, which follows trades volume-weighted
 * but can move only a capped step per trade, so a handful of rigged trades cannot redefine "fair" for everyone.
 *
 * Plain data, no world. UDAEconomySubsystem feeds it every market and stall trade.
 */
class DAGAMEPLAY_API FDATradeWatch
{
public:
	/** Records a trade. Trades with no seller or buyer, the same trader on both sides, or no goods are ignored. */
	void Observe(const FDATradeObservation& Trade, const FDATradeWatchRules& Rules);

	/** Scores every pair, receiver and trader at time Now and appends findings at or above ReportFloor. */
	void Evaluate(double Now, const FDATradeWatchRules& Rules, TArray<FDAEconomyFinding>& OutFindings) const;

	/** Fair price of a market, 0 if it has not traded. */
	double GetFairPrice(FName Venue, FName ItemId) const;

	const TMap<FString, FDATradePairStats>& GetPairs() const { return Pairs; }
	const TMap<FString, FDATradeMarketStats>& GetMarkets() const { return Markets; }

	/** The scores, exposed for tests and the admin view. */
	static float ScoreOffMarket(const FDATradePairStats& Pair, const FDATradeWatchRules& Rules);
	static float ScoreWash(const FDATradePairStats& Pair, const FDATradeWatchRules& Rules);
	/** How alt-like an account with this much play looks, 0..1 (unknown = 0). */
	static double AltLikeness(float PlayHours, const FDATradeWatchRules& Rules);
	static float Logistic(double Sum, const FDATradeWatchRules& Rules);

	static FString PairKey(FName X, FName Y);
	static FString MarketKey(FName Venue, FName ItemId);

	/** Restores saved stats (Persistence/DAEconomyWatchPersistence.h). */
	void Restore(TMap<FString, FDATradePairStats>&& InPairs, TMap<FString, FDATradeMarketStats>&& InMarkets);

	/** Decays every stat to time Now. Done on every Observe for the stats it touches, and here for all of them. */
	void DecayAll(double Now, const FDATradeWatchRules& Rules);

private:
	static double DecayFactor(double From, double To, const FDATradeWatchRules& Rules);
	static void DecayPair(FDATradePairStats& Pair, double Now, const FDATradeWatchRules& Rules);
	static void DecayMarket(FDATradeMarketStats& Market, double Now, const FDATradeWatchRules& Rules);
	void Trim(const FDATradeWatchRules& Rules);

	TMap<FString, FDATradePairStats> Pairs;
	TMap<FString, FDATradeMarketStats> Markets;
};
