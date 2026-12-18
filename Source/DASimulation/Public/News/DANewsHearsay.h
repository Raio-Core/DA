// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "News/DANewsTypes.h"
#include "DANewsHearsay.generated.h"

struct FDASettlementNews;

/** How market moves become news and how idle talk is made from the real world. Tuning only. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANewsHearsayRules
{
	GENERATED_BODY()

	/** Weight of each new trade in an item's running price (exponential average). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prices", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float PriceSmoothing = 0.2f;

	/** Trades seen before a price can be news: one odd sale on an empty market is not a trend. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prices", meta = (ClampMin = "1"))
	int32 MinTradesForNews = 5;

	/** A trade at this multiple of the running price is news. 1.3 = 30% dearer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prices", meta = (ClampMin = "1.0"))
	float RiseRatio = 1.3f;

	/** A trade at this multiple is news the other way. 0.75 = 25% cheaper. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prices", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FallRatio = 0.75f;

	/** One price report per item and region per this many sim hours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Prices", meta = (ClampMin = "0.0"))
	float PriceNewsCooldownSimHours = 12.f;

	/** How often each settlement makes a piece of idle talk from the world, in sim hours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Idle talk", meta = (ClampMin = "0.5"))
	float HearsayIntervalSimHours = 8.f;

	/** Chance a piece of idle talk gets it wrong: the wrong place, the wrong way round, or something that never was. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Idle talk", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FalseChance = 0.35f;

	/** How sure people are of idle talk (it is always hearsay). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Idle talk", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HearsayFidelity = 0.4f;

	/** What people fear on the roads when no beast has been named yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Idle talk")
	FString DefaultBeastLabel = TEXT("wolves");

	/** Beast news newer than this (sim hours) makes a sighting in that region true. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Idle talk", meta = (ClampMin = "0.0"))
	float SightingTruthWindowSimHours = 72.f;
};

/** An item's price in one region, as the market shows it. */
struct FDAPriceSignal
{
	FName Region;
	FName Item;
	/** Last trade / running price. 1 = steady. */
	float Ratio = 1.f;
};

/**
 * Running prices per region and item, fed every trade, so a sudden price is news. Plain data; deterministic.
 * Saved with the news (the running averages are part of what people "know" prices to be).
 */
struct DASIMULATION_API FDAPriceTracker
{
	struct FEntry
	{
		double Average = 0.0;
		int32 Trades = 0;
		/** Ratio of the last trade to the average before it. */
		float LastRatio = 1.f;
		double LastNewsSimTime = -1.0e12;

		bool operator==(const FEntry& Other) const
		{
			return Average == Other.Average && Trades == Other.Trades && LastRatio == Other.LastRatio && LastNewsSimTime == Other.LastNewsSimTime;
		}
	};

	/** Region|Item -> running price. */
	TMap<TPair<FName, FName>, FEntry> Entries;

	/**
	 * Feeds one trade. Fills OutNews and returns true when the trade is news (a rise or fall past the rules, after
	 * enough trades, outside the cooldown). OutNews has Kind, OriginRegion, Subject, Magnitude (the ratio), Channel
	 * Market and SimTime set.
	 */
	bool OnTrade(FName Region, FName Item, int64 UnitPrice, double NowSimSeconds, const FDANewsHearsayRules& Rules, FDANewsReport& OutNews);

	/** Every item and region whose last trade was off its running price, for idle talk. Sorted by region then item. */
	void GetSignals(TArray<FDAPriceSignal>& Out) const;

	/** The last trade's ratio for Item in Region, or 0 if never traded. */
	float GetRatio(FName Region, FName Item) const;
};

/** What a settlement's idle talk can draw on. */
struct FDANewsHearsayInput
{
	FName Region;
	/** Other regions people here have heard of (anchored), sorted by name. */
	TArray<FName> OtherRegions;
	const FDASettlementNews* Store = nullptr;
	TArray<FDAPriceSignal> Prices;
	/** Every store, for checking whether a sighting is true. */
	const TMap<FName, FDASettlementNews>* AllStores = nullptr;
	/** Factions known to be at war with each other, for muster talk: pairs (attacker, defender). */
	TArray<TPair<FName, FName>> Wars;
	double NowSimSeconds = 0.0;
	uint64 Seed = 0;
};

/**
 * Idle talk made from the real world: true or false claims people pass around, each tied to something the server can
 * check. Price talk reads the market, sightings read recent beast news, muster talk reads the war map. A share of it is
 * wrong (FalseChance): the wrong place, the wrong way round, or an alarm about nothing. Every claim is marked bTrue
 * on the server only, so quests and players can go and find out. Pure; deterministic.
 */
struct DASIMULATION_API FDANewsHearsay
{
	/** One piece of talk, or false when there is nothing to talk about. The report is local (Channel Hearsay). */
	static bool Make(const FDANewsHearsayInput& Input, const FDANewsHearsayRules& Rules, FDANewsReport& Out);

	/**
	 * Whether a hearsay claim holds now. Prices check the tracker; sightings check beast news in that region within the
	 * truth window; everything else returns its stored truth.
	 */
	static EDANewsVerdict Verify(const FDANewsReport& Claim, const FDAPriceTracker& Prices, const TMap<FName, FDASettlementNews>& Stores,
		double NowSimSeconds, const FDANewsHearsayRules& Rules);

	/** True when Region has beast news of Label newer than the truth window. */
	static bool HasRecentBeasts(const TMap<FName, FDASettlementNews>& Stores, FName Region, const FString& Label, double NowSimSeconds,
		const FDANewsHearsayRules& Rules);
};
