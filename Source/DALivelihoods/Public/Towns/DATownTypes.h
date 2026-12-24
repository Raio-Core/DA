// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DATownTypes.generated.h"

/**
 * What a settlement is as a town: the land it stands on, what a daily count of its real people and goods finds, and
 * the averages its decisions are made from. Plain data; the rules live in FDATownLedger. See Docs/TDD/15-Living-Towns.md.
 */

/** What the ground around a settlement can give. Set on each ADASettlement from Data/World/sundered_reach_land.json. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDATownLand
{
	GENERATED_BODY()

	/** False until the survey has been copied in: "nobody has looked", which is not the same as "barren". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land")
	bool bSurveyed = false;

	/** How well crops do here, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Fertility = 0.5f;

	/** Most field strips the dry, gentle ground within walking distance has room for. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land", meta = (ClampMin = "0"))
	int32 FieldRoom = 0;

	/** Share of the ground around that is woodland, stony, ore-bearing or salt shore, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Woodland = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Stone = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Ore = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Salt = 0.f;

	/** Metres to open water; negative = none near. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land")
	float WaterDistanceMetres = -1.f;

	/** Roads that end here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land", meta = (ClampMin = "0"))
	int32 RoadLinks = 0;
};

/** How a town is doing, judged from its averages. */
UENUM(BlueprintType)
enum class EDATownMood : uint8
{
	/** Well fed with food to spare, and safe. */
	Thriving,
	Steady,
	/** Food is running low, some go hungry, or people have been killed. */
	Strained,
	/** Many are starving, or it is being killed off. */
	Failing,
	/** Nobody lives here. */
	Empty,
};

DALIVELIHOODS_API const TCHAR* LexToString(EDATownMood Mood);

/** One living person as the count sees them. Built from an FDANpcRecord by FDATownCensusTaker; tests fill it by hand. */
struct DALIVELIHOODS_API FDATownResident
{
	/** DANpcArchetypePresets role; None for a custom archetype. */
	FName Role;
	/** Hunger the food in their pack would restore, and Hunger they lose per world day (both on the 0..1 need scale). */
	double FoodHeld = 0.0;
	double FoodPerDay = 0.0;
	bool bStarving = false;
	/** Neither working at the moment of the count nor seen in the fields in the last day. */
	bool bIdle = false;
	int64 Coins = 0;
};

/** What one daily count found in one settlement. Everything in it is counted from live records, nothing is estimated. */
struct DALIVELIHOODS_API FDATownCensus
{
	int32 People = 0;
	TMap<FName, int32> PeopleByRole;
	int32 Idle = 0;
	int32 Starving = 0;

	/** Summed over the living, on the Hunger scale. See FoodDays. Food listed on the market is not included. */
	double FoodHeld = 0.0;
	double FoodPerDay = 0.0;

	int64 Coins = 0;
	/** Building goods in people's packs (FDATownRules::MaterialItems). */
	TMap<FName, int32> Materials;

	int32 Fields = 0;
	int32 FieldsSown = 0;
	int32 Animals = 0;

	/** Deaths since the previous count, and how many of them were killings. */
	int32 Deaths = 0;
	int32 Killed = 0;

	/** World days the food in hand would feed everyone. 0 with nobody to feed. */
	double FoodDays() const { return FoodPerDay > 0.0 ? FoodHeld / FoodPerDay : 0.0; }
	double StarvingShare() const { return People > 0 ? static_cast<double>(Starving) / People : 0.0; }
	int32 CountRole(FName Role) const { return PeopleByRole.FindRef(Role); }

	void AddResident(const FDATownResident& Resident);
};

/** Running averages over FDATownRules::AverageDays, so one bad day does not turn a town upside down. */
struct DALIVELIHOODS_API FDATownAverages
{
	double People = 0.0;
	double FoodDays = 0.0;
	double StarvingShare = 0.0;
	double IdleShare = 0.0;
	/** People killed per day, as a share of the town. */
	double KilledShare = 0.0;

	bool operator==(const FDATownAverages& O) const
	{
		return People == O.People && FoodDays == O.FoodDays && StarvingShare == O.StarvingShare && IdleShare == O.IdleShare && KilledShare == O.KilledShare;
	}
};

/** One settlement's lasting record. Saved, apart from Latest, which the next count fills in again. */
struct DALIVELIHOODS_API FDATownState
{
	FName Region;
	FName FactionId;

	/** People have lived here at some time. A founded town that empties stays empty until something resettles it. */
	bool bFounded = false;
	/** How many it was founded with, for judging growth. */
	int32 FoundedPeople = 0;

	/** Days counted so far, and the world day of the last count (-1 = never). */
	int32 DaysCounted = 0;
	int64 LastCountDay = -1;
	/** Sim time of the last count, so deaths are counted once. */
	double LastCountSimSeconds = 0.0;
	/** World day it was first found empty; -1 while anyone lives here. */
	int64 EmptySinceDay = -1;

	FDATownAverages Averages;
	EDATownMood Mood = EDATownMood::Steady;

	/** The town's own store of building goods, by item. Real goods: what goes in was gathered or given, what leaves was used. */
	TMap<FName, int32> Store;

	/** Not saved. */
	FDATownCensus Latest;
	/** Not saved: set by the settlement at begin play. */
	FDATownLand Land;
};

/** Every number the town ledger uses. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDATownRules
{
	GENERATED_BODY()

	FDATownRules();

	/** Days the averages look back over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Count", meta = (ClampMin = "1", UIMax = "30"))
	int32 AverageDays = 7;

	/** World-clock hour of the daily count. Midday finds people at their work. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Count", meta = (ClampMin = "0.0", ClampMax = "23.9"))
	float CountHour = 12.f;

	/** Someone counts as starving once Hunger has sat at zero this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Count", meta = (ClampMin = "0.0", Units = "Hours"))
	float StarvingAfterSimHours = 24.f;

	/** Goods counted as building materials. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Count")
	TArray<FName> MaterialItems;

	/** Thriving needs at least this many days of food in hand... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mood", meta = (ClampMin = "0.0"))
	float ThrivingFoodDays = 12.f;

	/** ... and no more than this share starving. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ThrivingMaxStarvingShare = 0.02f;

	/** Below this many days of food, or above this share starving or killed per day, a town is strained. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mood", meta = (ClampMin = "0.0"))
	float StrainedFoodDays = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StrainedStarvingShare = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StrainedKilledShare = 0.01f;

	/** Above either of these a town is failing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FailingStarvingShare = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mood", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FailingKilledShare = 0.05f;
};
