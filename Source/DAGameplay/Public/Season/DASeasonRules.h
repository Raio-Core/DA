// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DASeasonRules.generated.h"

/**
 * Seasonal PvP rules: the plain-data part, so the schedule and the modifiers can be tested without a world.
 *
 * One PvP rule is active at a time. A season's rule (UDAPvPSeasonRule) carries three sets of numbers:
 *  - infamy and bounty modifiers (FDAPvPSeasonModifiers, read by the infamy rules),
 *  - death-loot modifiers (FDASeasonLootModifiers below, applied to the zone's drop rules before a death drop),
 *  - player-versus-player damage modifiers (FDASeasonDamageModifiers below, read by the damage calculation).
 * Every default is neutral, so an empty rule changes nothing.
 *
 * The zone tier stays the hard rule: a season can make the borderland drop more or less, but it can never make the
 * heartland drop anything, make the wilds keep anything, or touch the three Tether slots (those are decided by
 * FDADeathDrop from the tier, not from the shares).
 */

/** Death-loot modifiers for one season. Applied on the server to a copy of the zone's FDADeathDropRules. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASeasonLootModifiers
{
	GENERATED_BODY()

	/** Shortest life a loot container may be given, matching the clamp on FDADeathDropRules. */
	static constexpr float MinContainerLifetimeSeconds = 10.f;

	/** Borderland only: scales the share of carried items that drop. The result is clamped to 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "4.0"))
	float PartialInventoryDropShareMultiplier = 1.f;

	/** Borderland only: scales the share of worn gear (outside Tether slots) that drops. Clamped to 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "4.0"))
	float PartialEquipmentDropShareMultiplier = 1.f;

	/** Borderland and wilds: scales how long only the victim and killer may loot the remains. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "4.0"))
	float ExclusiveLootSecondsMultiplier = 1.f;

	/** Borderland and wilds: scales how long the remains stay in the world (never below 10 seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "4.0"))
	float ContainerLifetimeMultiplier = 1.f;

	/** True when applying these would change nothing. */
	bool IsNeutral() const;

	/**
	 * Changes Rules for a death in Tier. Safe is never touched (nothing drops there whatever the numbers say).
	 * Shares only change in Partial, because the drop rules ignore shares in Full. Bad numbers (NaN, negative) act as 0.
	 */
	void Apply(EDAZoneRiskTier Tier, FDADeathDropRules& Rules) const;

	/** False with a reason when a number is negative or not a number. */
	bool Validate(FString& OutError) const;
};

/** Player-versus-player damage modifiers for one season, by the zone tier the target stands in. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASeasonDamageModifiers
{
	GENERATED_BODY()

	/** Highest multiplier the damage calculation will use, whatever the data says. A guard against typos (20 for 2.0). */
	static constexpr float MaxPvPDamageMultiplier = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0", ClampMax = "5.0", UIMin = "0.0", UIMax = "2.0"))
	float SafePvPDamageMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0", ClampMax = "5.0", UIMin = "0.0", UIMax = "2.0"))
	float PartialPvPDamageMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0", ClampMax = "5.0", UIMin = "0.0", UIMax = "2.0"))
	float FullPvPDamageMultiplier = 1.f;

	/** True when every tier is exactly 1. */
	bool IsNeutral() const;

	/** The multiplier for a hit on a player standing in Tier, clamped to 0..MaxPvPDamageMultiplier (NaN gives 1). */
	float GetPvPMultiplier(EDAZoneRiskTier Tier) const;

	/** False with a reason when a number is negative, above the cap or not a number. */
	bool Validate(FString& OutError) const;
};

/** One season's place on the calendar, as whole UTC seconds. Plain data, built from UDASeasonDefinition. */
struct DAGAMEPLAY_API FDASeasonWindow
{
	FName SeasonId;
	/** First second of the season (inclusive). */
	int64 StartUnix = 0;
	/** First second after the season (exclusive). */
	int64 EndUnix = 0;

	FDASeasonWindow() = default;
	FDASeasonWindow(FName InId, int64 InStart, int64 InEnd) : SeasonId(InId), StartUnix(InStart), EndUnix(InEnd) {}

	bool Contains(int64 NowUnix) const { return NowUnix >= StartUnix && NowUnix < EndUnix; }
};

/** What the schedule says applies at a moment. */
struct DAGAMEPLAY_API FDASeasonResolution
{
	/** The season in force, or INDEX_NONE for the off-season. */
	int32 ActiveIndex = INDEX_NONE;
	/** The next season to start after now, or INDEX_NONE when none is scheduled. */
	int32 NextIndex = INDEX_NONE;
	/** True when ActiveIndex came from a forced season rather than the clock. */
	bool bForced = false;
};

/** Pure season calendar rules. */
struct DAGAMEPLAY_API FDASeasonSchedule
{
	/**
	 * The season whose window contains NowUnix. If windows overlap (Validate reports that), the one that started
	 * latest wins, and on a tie the earlier entry. INDEX_NONE in a gap or outside every season.
	 */
	static int32 FindActive(TConstArrayView<FDASeasonWindow> Windows, int64 NowUnix);

	/** The season with the earliest start after NowUnix (ties: earlier entry), or INDEX_NONE. */
	static int32 FindNext(TConstArrayView<FDASeasonWindow> Windows, int64 NowUnix);

	/** The entry with this ID, or INDEX_NONE. None never matches. */
	static int32 FindById(TConstArrayView<FDASeasonWindow> Windows, FName SeasonId);

	/**
	 * Active and next season at NowUnix. A ForcedSeasonId that names an entry wins over the clock (bForced true);
	 * an unknown or None forced ID is ignored. Next is always from the clock.
	 */
	static FDASeasonResolution Resolve(TConstArrayView<FDASeasonWindow> Windows, int64 NowUnix, FName ForcedSeasonId = NAME_None);

	/**
	 * Calendar problems, one line each: a missing ID, a repeated ID, a window that ends at or before it starts, and
	 * two windows that overlap. True when there are none.
	 */
	static bool Validate(TConstArrayView<FDASeasonWindow> Windows, TArray<FString>& OutErrors);
};
