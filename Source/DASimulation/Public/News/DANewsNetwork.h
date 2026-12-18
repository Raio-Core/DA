// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "News/DANewsTypes.h"
#include "DANewsNetwork.generated.h"

struct FDASimRandom;

/** How settlement news is kept and how it travels. Tuning only; Project Settings > Game > DarkAge News. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANewsRules
{
	GENERATED_BODY()

	/** Most reports one settlement keeps. When full, the least relevant is dropped if the new one matters more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Store", meta = (ClampMin = "1", UIMax = "256"))
	int32 ReportsPerSettlement = 64;

	/** Sim hours for an ordinary report's relevance to halve. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Store", meta = (ClampMin = "0.1"))
	float HalfLifeSimHours = 48.f;

	/** Killings, war and bosses stay in people's mouths longer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Store", meta = (ClampMin = "0.1"))
	float GraveHalfLifeSimHours = 120.f;

	/** Prices go stale fast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Store", meta = (ClampMin = "0.1"))
	float MarketHalfLifeSimHours = 12.f;

	/** A report whose relevance falls below this is forgotten. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Store", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ForgetBelowRelevance = 0.05f;

	/** Relevance added when the same story arrives again by another road. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Store", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RepeatReinforce = 0.15f;

	/** Speeds, in cm of straight-line distance per sim hour. 400000 = 4 km/h, a walker. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "1.0"))
	float WordOfMouthCmPerSimHour = 400000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "1.0"))
	float CaravanCmPerSimHour = 600000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "1.0"))
	float HeraldCmPerSimHour = 1500000.f;

	/** News goes no further than this from where it happened. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxSpreadCm = 4000000.f;

	/** Fidelity lost per km travelled by word of mouth or caravan. Heralds lose a quarter of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FidelityLossPerKm = 0.025f;

	/** A copy this unfaithful does not travel on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinFidelityToSpread = 0.2f;

	/** Below this fidelity a copy may forget who did it (a roll on 1 - fidelity). Never swaps in someone else. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ForgetActorBelowFidelity = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ForgetPlaceBelowFidelity = 0.4f;

	/** Magnitude is multiplied by 1 + U(-0.3, 1) x this x km/10: on average stories grow with distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fidelity", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float ExaggerationPer10Km = 0.25f;

	/**
	 * Chance, scaled by 1 - fidelity, that a far copy tells another story: a battle's winner swaps, an assault becomes a
	 * killing, a price rise becomes a fall. Such a copy is marked untrue. Never changes who did it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TurnStoryChance = 0.35f;

	/** Most news on the road at once. The oldest pending delivery is dropped past this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Budget", meta = (ClampMin = "0"))
	int32 MaxPendingDeliveries = 20000;

	/** World seed for every news roll. Same seed + same events = same news everywhere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Determinism")
	int64 Seed = 0x0DA0E55;
};

/** What Add did with a report. */
enum class EDANewsAddResult : uint8
{
	Added,
	AddedByEviction,
	/** The same story was already known here: relevance and maybe fidelity went up. */
	Reinforced,
	/** Not kept: the store is full of things that matter more, or the report is empty. */
	Ignored,
};

/**
 * One settlement's shared memory of recent events: at most ReportsPerSettlement reports, the least relevant dropped
 * first. Plain data and static-free rules; deterministic. The order of Reports is not meaningful (use GetSorted).
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDASettlementNews
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	FName Region;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	TArray<FDANewsReport> Reports;

	/**
	 * Keeps a report. The same story (event and version) merges: relevance goes up, the more faithful copy's details win.
	 * A different version of a known event is kept beside it. When full, drops the least relevant (then oldest, then
	 * lowest EventId) if the new one is more relevant.
	 */
	EDANewsAddResult Add(const FDANewsReport& Report, const FDANewsRules& Rules);

	/** Fades every report over DtSimSeconds and forgets those below the threshold. Returns how many were forgotten. */
	int32 Fade(const FDANewsRules& Rules, double DtSimSeconds);

	/** Most relevant first, then newest, then EventId. */
	void GetSorted(TArray<const FDANewsReport*>& Out) const;

	/** Number of different versions of EventId known here. */
	int32 CountVersions(int64 EventId) const;

	const FDANewsReport* FindBest(int64 EventId) const;

	/** Relevance-weighted sum of violent news (killings, assaults, robberies, beasts, war): a hook for settlement fear. */
	float GetThreat() const;

	static float HalfLifeFor(EDANewsKind Kind, const FDANewsRules& Rules);
	static bool IsGrave(EDANewsKind Kind);
};

/** A copy of a report on its way to another settlement. */
struct FDANewsDelivery
{
	double ArriveSimTime = 0.0;
	/** The copy as it will arrive (already blurred for the distance). */
	FDANewsReport Report;
	/** Tie-break so deliveries due at the same time arrive in a fixed order. */
	int64 Sequence = 0;

	bool operator==(const FDANewsDelivery& Other) const
	{
		return ArriveSimTime == Other.ArriveSimTime && Report == Other.Report && Sequence == Other.Sequence;
	}
};

/**
 * All settlements' news and the roads between them, as plain C++. UDANewsSubsystem owns one.
 *
 * - Post: something happened in a region. It goes into that region's store at once, and a copy is scheduled for every
 *   other anchored region within MaxSpreadCm, arriving after distance / channel speed with fidelity lost on the way.
 * - Advance: delivers every copy that is due, in (time, sequence) order.
 *
 * Regions are known by an anchor point (a settlement's location, or the middle of its NPCs' homes). Distance between
 * anchors is straight-line until the road graph exists; cutting roads does not cut news off yet.
 *
 * Determinism: every roll is seeded from (Rules.Seed, EventId, destination region), so the same events give the same
 * copies whatever order regions were anchored in.
 */
class DASIMULATION_API FDANewsNetwork
{
public:
	/** Sets (or moves) a region's anchor point. */
	void SetAnchor(FName Region, const FVector& Location);
	bool HasAnchor(FName Region) const { return Anchors.Contains(Region); }
	const TMap<FName, FVector>& GetAnchors() const { return Anchors; }

	/**
	 * Records an event. Assigns and returns its EventId (0 if the report is empty or has no origin region).
	 * Report.OriginRegion is where it happened; Region, Hops and ArrivedSimTime are filled in here.
	 * Channel picks the travel speed: Herald for war, Caravan for prices, WordOfMouth for the rest; Market and
	 * Hearsay stay where they are posted.
	 */
	int64 Post(const FDANewsReport& Report, double NowSimSeconds, const FDANewsRules& Rules);

	/** Puts a report straight into one region's store, with no travel. Hearsay and tests use it. Returns its EventId. */
	int64 PostLocal(const FDANewsReport& Report, double NowSimSeconds, const FDANewsRules& Rules);

	/** Delivers every copy due by NowSimSeconds. Calls OnArrived (if set) for each copy a store kept. Returns how many arrived. */
	int32 Advance(double NowSimSeconds, const FDANewsRules& Rules, TFunctionRef<void(const FDANewsReport&)> OnArrived);
	int32 Advance(double NowSimSeconds, const FDANewsRules& Rules);

	/** Fades every store. */
	int32 Fade(const FDANewsRules& Rules, double DtSimSeconds);

	/** The copy a destination would get: blurred for Distance. Pure apart from Random. */
	static FDANewsReport MakeCopy(const FDANewsReport& Source, FName Destination, double DistanceCm, double ArriveSimTime,
		const FDANewsRules& Rules, FDASimRandom& Random);

	/** Speed for a channel, cm per sim hour. 0 for channels that don't travel. */
	static double SpeedFor(EDANewsChannel Channel, const FDANewsRules& Rules);

	/** What a report's story turns into when it turns (see TurnStoryChance), or the same kind when it can't. */
	static EDANewsKind TurnedKind(EDANewsKind Kind);

	const FDASettlementNews* FindStore(FName Region) const { return Stores.Find(Region); }
	FDASettlementNews& FindOrAddStore(FName Region);
	const TMap<FName, FDASettlementNews>& GetStores() const { return Stores; }
	const TArray<FDANewsDelivery>& GetPending() const { return Pending; }
	int64 GetNextEventId() const { return NextEventId; }
	int64 GetNextSequence() const { return NextSequence; }

	/** Puts everything back after a load. Pending must already be valid copies. */
	void Restore(TMap<FName, FDASettlementNews>&& InStores, TArray<FDANewsDelivery>&& InPending, int64 InNextEventId, int64 InNextSequence);

private:
	void Schedule(FDANewsDelivery&& Delivery, const FDANewsRules& Rules);

	TMap<FName, FVector> Anchors;
	TMap<FName, FDASettlementNews> Stores;
	/** Kept sorted by (ArriveSimTime, Sequence). */
	TArray<FDANewsDelivery> Pending;
	int64 NextEventId = 1;
	int64 NextSequence = 1;
};
