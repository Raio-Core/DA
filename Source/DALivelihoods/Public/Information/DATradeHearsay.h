// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DATradeHearsay.generated.h"

class FDASaveReader;
class FDASaveWriter;
struct FDARegionalMarket;

/** What a remembered price was: a sale that happened, an asking price, or what buyers were offering. */
UENUM(BlueprintType)
enum class EDAPriceBasis : uint8
{
	/** The last price an item actually changed hands at. */
	LastTrade,
	/** The cheapest seller's asking price. */
	Asking,
	/** The best buyer's offer. */
	Offered,
};

/** How old a piece of hearsay is, in the words a tavern-keeper would use. */
UENUM(BlueprintType)
enum class EDAHearsayFreshness : uint8
{
	Fresh,
	Recent,
	Stale,
};

/**
 * A road that word travels along between two market regions: caravans, drovers, pedlars. Hearsay moves only along
 * routes (or with players who walk it). TravelWorldHours is how long the news takes to arrive, in world hours.
 */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDATradeRoute
{
	GENERATED_BODY()

	/** A DAMarketRegion asset name, as the market uses (for example MarketRegion_Heartland). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay")
	FName FromRegion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay")
	FName ToRegion;

	/** World hours for word to make the trip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "0.1", Units = "Hours"))
	float TravelWorldHours = 12.f;

	/** Word goes both ways along this road. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay")
	bool bBothWays = true;
};

/** Tuning for trade hearsay. Every number is a first proposal. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDATradeHearsayRules
{
	GENERATED_BODY()

	/** World hours between snapshots of each market that caravans carry out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "0.5", Units = "Hours"))
	float SnapshotIntervalWorldHours = 6.f;

	/** Items noted per snapshot. Markets with more items rotate through them over successive snapshots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "1", ClampMax = "50"))
	int32 ItemsPerSnapshot = 12;

	/**
	 * How many tellings a price survives. 1 = only the caravan that saw it reports it; 3 = it can be passed on twice more
	 * to regions further down the road. Each telling after the first blurs the price.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "1", ClampMax = "6"))
	int32 MaxHops = 3;

	/** Extra world hours at each town before news moves on (it has to be told over a few drinks first). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "0.0", Units = "Hours"))
	float RelayDelayWorldHours = 2.f;

	/** How far each retelling can drift the price, in basis points (100 = 1%). The first telling is exact. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "0", ClampMax = "5000"))
	int32 BlurBasisPointsPerHop = 400;

	/** World hours after a price was seen before nobody repeats it any more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "1.0", Units = "Hours"))
	float ForgetAfterWorldHours = 24.f * 14.f;

	/** Prices younger than this are "fresh". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "0.0", Units = "Hours"))
	float FreshWorldHours = 12.f;

	/** Prices older than this are "stale". Between the two they are "recent". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "0.0", Units = "Hours"))
	float StaleWorldHours = 72.f;

	/** Most remembered prices per region. The oldest go first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "1", ClampMax = "2000"))
	int32 MaxEntriesPerRegion = 150;

	/** Most pieces of news on the road at once, across the world. New news is dropped while the roads are full. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "16", ClampMax = "100000"))
	int32 MaxInTransit = 8192;

	/** Lines a teller speaks per visit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay", meta = (ClampMin = "1", ClampMax = "20"))
	int32 LinesPerTelling = 5;

	/** Seeds the price blur so the same world tells the same story. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hearsay")
	int32 Seed = 7;
};

/** One price as seen in a market. */
struct DALIVELIHOODS_API FDAPriceNote
{
	FName ItemId;
	int64 Price = 0;
	EDAPriceBasis Basis = EDAPriceBasis::LastTrade;
};

/** What a caravan writes down as it leaves a market: a few prices and the moment they were true. */
struct DALIVELIHOODS_API FDAMarketSnapshot
{
	FName Region;
	double TakenAtHours = 0.0;
	TArray<FDAPriceNote> Notes;

	/**
	 * Notes up to MaxItems items with a price in Market. Prefers the last trade, then the asking price, then the best offer.
	 * Items are taken in ID order starting at Rotation x MaxItems, wrapping, so successive snapshots cover a large market.
	 */
	static FDAMarketSnapshot Take(const FDARegionalMarket& Market, double NowHours, int32 MaxItems, int32 Rotation = 0);
};

/** One remembered price in one region: where it came from, when it was true, and how many tellings it went through. */
struct DALIVELIHOODS_API FDAHearsayEntry
{
	FName SourceRegion;
	FName ItemId;
	/** The price as it is told here. Blurred after the first telling. */
	int64 Price = 0;
	EDAPriceBasis Basis = EDAPriceBasis::LastTrade;
	/** World hours when the price was true in SourceRegion. */
	double ObservedAtHours = 0.0;
	/** World hours when the news reached this region. */
	double HeardAtHours = 0.0;
	/** 1 = brought straight from the source; more = passed on. */
	int32 Hops = 1;
};

/** News on the road: arrives at ToRegion at ArrivesAtHours. */
struct DALIVELIHOODS_API FDAHearsayPacket
{
	FName ToRegion;
	/** The region it was carried from, so it is not carried straight back. */
	FName FromRegion;
	double ArrivesAtHours = 0.0;
	/** The entry as it will be told on arrival (Hops already counts this trip). */
	FDAHearsayEntry Entry;
};

/** One price as a player hears it. */
struct DALIVELIHOODS_API FDAHearsayReport
{
	FName SourceRegion;
	FName ItemId;
	int64 Price = 0;
	EDAPriceBasis Basis = EDAPriceBasis::LastTrade;
	double AgeHours = 0.0;
	int32 Hops = 1;
	EDAHearsayFreshness Freshness = EDAHearsayFreshness::Fresh;
};

/** What the last Advance did. For logs and tests. */
struct DALIVELIHOODS_API FDAHearsayAdvanceStats
{
	int32 Delivered = 0;
	int32 Learned = 0;
	int32 Ignored = 0;
	int32 Forwarded = 0;
	int32 Forgotten = 0;
	int32 Dropped = 0;
};

/**
 * Prices that travel. Every market's prices are copied, with the time they were true, into packets that move along
 * trade routes and arrive hours later. Each region keeps the newest word it has of each item in each other region,
 * and may pass it on, blurred a little each time, up to MaxHops tellings. Nothing here trades: hearsay is information
 * only, so markets stay local and hauling stays physical.
 *
 * Plain C++ on the world clock (world hours); no actor, world or UObject. UDAInformationSubsystem owns one on the server.
 *
 * Determinism: blur is a hash of (Seed, source, item, time seen, telling), and packets are delivered in a fixed order,
 * so the same world and seed give the same rumours.
 */
class DALIVELIHOODS_API FDATradeHearsayNetwork
{
public:
	/** Hard limits on saved data, so a damaged file can't allocate without bound. */
	static constexpr int32 MaxSavedRegions = 4096;
	static constexpr int32 MaxSavedEntries = 200000;

	/** Replaces the roads. Self-routes and empty names are dropped; a duplicate road keeps the shortest time. */
	void SetRoutes(TConstArrayView<FDATradeRoute> Routes);

	/** The regions reachable in one trip from Region, with travel hours, in name order. */
	TArray<TPair<FName, double>> GetNeighbours(FName Region) const;

	int32 NumRoutes() const;

	/**
	 * Sends a market's snapshot down every road out of its region (first telling). Returns packets sent.
	 * Packets beyond Rules.MaxInTransit are dropped.
	 */
	int32 Dispatch(const FDAMarketSnapshot& Snapshot, const FDATradeHearsayRules& Rules);

	/**
	 * A traveller (a player) brings word of Snapshot's market straight into ToRegion at NowHours: first-hand, no road needed.
	 * It is delivered at the next Advance and then spreads from there like any other news. Returns packets queued.
	 */
	int32 CarryByTraveller(const FDAMarketSnapshot& Snapshot, FName ToRegion, double NowHours, const FDATradeHearsayRules& Rules);

	/** Delivers every packet due by NowHours (including ones passed on in this call), then forgets old news. */
	FDAHearsayAdvanceStats Advance(double NowHours, const FDATradeHearsayRules& Rules);

	/**
	 * What people in Region have heard of prices elsewhere, freshest first. Never includes Region's own market (that is
	 * on the board). ItemFilter limits it to one item; MaxReports 0 = all.
	 */
	void Query(FName Region, double NowHours, const FDATradeHearsayRules& Rules, TArray<FDAHearsayReport>& OutReports,
		FName ItemFilter = NAME_None, int32 MaxReports = 0) const;

	int32 NumEntries(FName Region) const;
	int32 NumInTransit() const { return InTransit.Num(); }
	const TArray<FDAHearsayPacket>& GetInTransit() const { return InTransit; }

	/** A price passed on once more: drifts by up to BlurBasisPointsPerHop either way, then rounds the way people speak. */
	static int64 RetellPrice(int64 Price, const FDAHearsayEntry& Entry, int32 NewHops, const FDATradeHearsayRules& Rules);

	/** Rounds a price the way people say it: 47 stays, 143 -> 145, 1,234 -> 1,230, 12,345 -> 12,300. Never below 1. */
	static int64 RoundForSpeech(int64 Price);

	static EDAHearsayFreshness GetFreshness(double AgeHours, const FDATradeHearsayRules& Rules);

	/** "Two days back, Iron Ingot fetched 19 coin at Coldford." Names are passed in so this stays free of assets. */
	static FString FormatReport(const FDAHearsayReport& Report, const FString& RegionName, const FString& ItemName);

	/** "MarketRegion_ColdfordMarches" -> "Coldford Marches". */
	static FString PrettyRegionName(FName RegionId);

	// ---- Saving ----

	/** Boards and packets on the road, sorted so the bytes are stable. Routes are tuning, not saved. */
	void Write(FDASaveWriter& Writer) const;

	/** All or nothing: on failure this network is left as it was. */
	bool Read(FDASaveReader& Reader, FString& OutError);

	/** Pulls every time back to at most NowHours (a save from a clock ahead of this one). */
	void ClampToNow(double NowHours);

private:
	/** Takes Entry into Region's board if it is newer word than what is there. True if it changed the board. */
	bool Merge(FName Region, const FDAHearsayEntry& Entry, const FDATradeHearsayRules& Rules);

	void Forward(FName AtRegion, FName CameFrom, const FDAHearsayEntry& Entry, double ArrivedAt, const FDATradeHearsayRules& Rules, FDAHearsayAdvanceStats& Stats);

	bool Enqueue(const FDAHearsayPacket& Packet, const FDATradeHearsayRules& Rules);

	/** One way: From -> list of (To, hours). */
	TMap<FName, TArray<TPair<FName, double>>> Legs;
	TMap<FName, TArray<FDAHearsayEntry>> Boards;
	TArray<FDAHearsayPacket> InTransit;
};
