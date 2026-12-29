// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAPlightTypes.generated.h"

/**
 * Village plight: settlements that really decline (famine, sickness, blight, broken works, raiders, wildlife, lost hands),
 * recover on their own or worsen when ignored, and ask passing players for help. What a player does about it (helps,
 * half-helps, walks past, takes the job and drops it, or profits from it) becomes standing with that village and its
 * faction, NPC memories and gossip that travels from village to village, fading with distance and time.
 *
 * Standing never changes a price: every player pays the same at the same market and moment. It changes who will talk to
 * a player, deal with them at all, offer them work, and trust them with the most pressing pleas.
 *
 * Every rule here is a smooth curve of several inputs, tuned in Project Settings > DarkAge Village Plight. Nothing is a
 * fixed percentage. Plain data and pure rules; see Docs/TDD/28-Village-Plight.md.
 */

/** What is wrong at a settlement. Each has its own pressure, causes and quests. */
UENUM(BlueprintType)
enum class EDAPlightCause : uint8
{
	/** Hungry people and thin stores. */
	Famine,
	/** A sickness going through the village: crowding, hunger, season and the unburied dead feed it. */
	Sickness,
	/** Rootrot pressing on the fields and crops rotting where they stand. */
	Blight,
	/** The village's works (walls, wells, bridges, mills) falling apart faster than hands can mend them. */
	BrokenWorks,
	/** Bandits who smell full stores, a weak watch and a lonely road. */
	Raiders,
	/** Wolves and worse, bold in winter and near the wilds. */
	Wildlife,
	/** Too few hands: the dead and the sick leave work undone. */
	LostLabour,
	Count UMETA(Hidden),
};

/** How a settlement is doing, from its wellbeing. Thresholds are designer options (FDAPlightWellbeingRules). */
UENUM(BlueprintType)
enum class EDAPlightBand : uint8
{
	Thriving,
	Healthy,
	Strained,
	Struggling,
	Desperate,
	Collapsing,
};

/** What a player did about a village in need. Each is worth standing by its own curves (FDAPlightStandingRules). */
UENUM(BlueprintType)
enum class EDAPlightDeed : uint8
{
	/** Brought what was asked, or a good share of it. */
	Relieved,
	/** Brought some of it: still counts, less. */
	PartlyRelieved,
	/** Was there while the village begged and did nothing. Weighs by how long they stayed and how bad it was. */
	Ignored,
	/** Took the plea and dropped it. Worse than never taking it. */
	Abandoned,
	/** Sold the village what it needed at a price far above what it was worth before the trouble. */
	Profiteered,
};

/** How a village treats a player, from standing. Thresholds are designer options. Prices never depend on it. */
UENUM(BlueprintType)
enum class EDAPlightWelcome : uint8
{
	/** Won't trade with them, won't ask them for anything, turns away from them. */
	Shunned,
	/** Trades, but won't trust them with its pleas. */
	Wary,
	Neutral,
	/** Greets them warmly and asks them first. */
	Welcome,
	/** Trusts them with its most desperate pleas. */
	Trusted,
};

/** How a curve bends between its ends. */
UENUM(BlueprintType)
enum class EDAPlightEase : uint8
{
	Linear,
	/** Slow start, steep end. */
	EaseIn,
	/** Steep start, slow end. */
	EaseOut,
	/** S-shaped (smoothstep). */
	Smooth,
	/** A flatter S (smootherstep). */
	Smoother,
};

/**
 * A smooth, tunable response: In maps to Out along Ease, clamped at both ends. Every plight rule is built from these, so a
 * designer can bend any of them without code.
 */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightCurve
{
	GENERATED_BODY()

	FDAPlightCurve() = default;
	FDAPlightCurve(float InInFrom, float InInTo, float InOutFrom, float InOutTo, EDAPlightEase InEase = EDAPlightEase::Smooth)
		: InFrom(InInFrom), InTo(InInTo), OutFrom(InOutFrom), OutTo(InOutTo), Ease(InEase)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve")
	float InFrom = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve")
	float InTo = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve")
	float OutFrom = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve")
	float OutTo = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve")
	EDAPlightEase Ease = EDAPlightEase::Smooth;

	/** Out for In: OutFrom at or below InFrom, OutTo at or above InTo, eased between. InTo may be below InFrom (a falling input). */
	float Eval(float In) const;
};

/** Per-season multipliers, spring to winter. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightSeasons
{
	GENERATED_BODY()

	FDAPlightSeasons() = default;
	FDAPlightSeasons(float InSpring, float InSummer, float InAutumn, float InWinter) : Spring(InSpring), Summer(InSummer), Autumn(InAutumn), Winter(InWinter) {}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season", meta = (ClampMin = "0.0"))
	float Spring = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season", meta = (ClampMin = "0.0"))
	float Summer = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season", meta = (ClampMin = "0.0"))
	float Autumn = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season", meta = (ClampMin = "0.0"))
	float Winter = 1.f;

	/** 0 spring, 1 summer, 2 autumn, 3 winter. */
	float Get(int32 SeasonIndex) const;
};

/** How fast a pressure follows what drives it: rises at one speed, eases at another (per sim day, 0..). */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightResponse
{
	GENERATED_BODY()

	FDAPlightResponse() = default;
	FDAPlightResponse(float InRise, float InFall) : RisePerDay(InRise), FallPerDay(InFall) {}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Response", meta = (ClampMin = "0.0"))
	float RisePerDay = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Response", meta = (ClampMin = "0.0"))
	float FallPerDay = 0.25f;

	/** Value moved toward Target over DtDays: exponential approach, never overshooting. */
	float Approach(float Value, float Target, float DtDays) const;
};

// ---------------------------------------------------------------------------------------------------------------------
// Rules per cause
// ---------------------------------------------------------------------------------------------------------------------

USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightFamineRules
{
	GENERATED_BODY()

	/** Hunger level (village health's Hunger, 0..1) to famine pressure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Famine")
	FDAPlightCurve HungerToPressure = FDAPlightCurve(0.05f, 0.7f, 0.f, 1.f, EDAPlightEase::Smooth);

	/** Days of food held per living person to how short the stores feel (1 = empty, 0 = safe). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Famine")
	FDAPlightCurve StoreDaysToShortfall = FDAPlightCurve(0.5f, 4.f, 1.f, 0.f, EDAPlightEase::EaseOut);

	/** How much thin stores add to famine, by season: they matter most going into winter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Famine")
	FDAPlightSeasons ShortfallWeight = FDAPlightSeasons(0.15f, 0.1f, 0.35f, 0.45f);

	/** Food units one person eats in a day, for counting days of stores. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Famine", meta = (ClampMin = "0.1"))
	float MealsPerPersonDay = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Famine")
	FDAPlightResponse Response = FDAPlightResponse(0.8f, 0.35f);
};

USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightSicknessRules
{
	GENERATED_BODY()

	/** Base spread per day: each sick person makes this many of the susceptible sick, before the multipliers below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness|Spread", meta = (ClampMin = "0.0"))
	float BaseContagion = 0.32f;

	/** People per home to a spread multiplier: crowded houses pass it on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness|Spread")
	FDAPlightCurve CrowdingToSpread = FDAPlightCurve(0.8f, 2.5f, 0.7f, 1.8f, EDAPlightEase::Smooth);

	/** Hunger level to a spread multiplier: the hungry catch it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness|Spread")
	FDAPlightCurve HungerToSpread = FDAPlightCurve(0.f, 0.8f, 0.8f, 2.2f, EDAPlightEase::EaseIn);

	/** Recent deaths per living person to a spread multiplier: the unburied dead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness|Spread")
	FDAPlightCurve CorpsesToSpread = FDAPlightCurve(0.f, 0.25f, 1.f, 1.8f, EDAPlightEase::EaseOut);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness|Spread")
	FDAPlightSeasons SeasonSpread = FDAPlightSeasons(1.1f, 0.75f, 0.95f, 1.35f);

	/** Share of the sick who get better per day, before the fed multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness|Recovery", meta = (ClampMin = "0.0"))
	float BaseRecovery = 0.2f;

	/** How fed people are (1 - hunger level) to a recovery multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness|Recovery")
	FDAPlightCurve FedToRecovery = FDAPlightCurve(0.2f, 1.f, 0.45f, 1.2f, EDAPlightEase::Smooth);

	/** Days for those who got over it to lose half their protection. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness|Recovery", meta = (ClampMin = "1.0"))
	float ImmunityHalfLifeDays = 45.f;

	/**
	 * How ripe the village is for an outbreak (spread x susceptible share, before any are sick) to the chance per day that
	 * someone falls ill and starts one. A chance from the village's own state, not a fixed roll.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness|Outbreaks")
	FDAPlightCurve RipenessToOutbreakChance = FDAPlightCurve(0.2f, 0.7f, 0.f, 0.09f, EDAPlightEase::EaseIn);

	/** Share of the village that falls ill when an outbreak starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness|Outbreaks", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OutbreakSeedShare = 0.08f;

	/** Sick share to sickness pressure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness")
	FDAPlightCurve SickShareToPressure = FDAPlightCurve(0.01f, 0.35f, 0.f, 1.f, EDAPlightEase::EaseOut);

	/** Sick share to how much of a sick person's rest is drained each day: the sick lie abed instead of working. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sickness|Effects")
	FDAPlightCurve SickShareToRestDrain = FDAPlightCurve(0.f, 0.4f, 0.f, 0.35f, EDAPlightEase::Smooth);
};

USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightBlightRules
{
	GENERATED_BODY()

	/** Rootrot level (village health's Rootrot, 0..1) to blight pressure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blight")
	FDAPlightCurve RootrotToPressure = FDAPlightCurve(0.05f, 0.8f, 0.f, 1.f, EDAPlightEase::Smooth);

	/** Share of fields that rotted recently to blight pressure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blight")
	FDAPlightCurve RottedShareToPressure = FDAPlightCurve(0.f, 0.4f, 0.f, 0.8f, EDAPlightEase::EaseOut);

	/** Weather severity (0..1, wet and cold) to a blight multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blight")
	FDAPlightCurve WeatherToMultiplier = FDAPlightCurve(0.f, 1.f, 0.85f, 1.25f, EDAPlightEase::Linear);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blight")
	FDAPlightResponse Response = FDAPlightResponse(0.5f, 0.15f);
};

USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightWorksRules
{
	GENERATED_BODY()

	/** Condition (0..1) lost per day before weather. Used when a village has no placed public works to read. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Works|Wear", meta = (ClampMin = "0.0"))
	float WearPerDay = 0.009f;

	/** Weather severity to a wear multiplier: storms and frost break things. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Works|Wear")
	FDAPlightCurve WeatherToWear = FDAPlightCurve(0.f, 1.f, 0.6f, 2.4f, EDAPlightEase::EaseIn);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Works|Wear")
	FDAPlightSeasons SeasonWear = FDAPlightSeasons(1.f, 0.7f, 1.1f, 1.6f);

	/** Condition mended per day with every hand free to mend. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Works|Repair", meta = (ClampMin = "0.0"))
	float RepairPerDay = 0.012f;

	/** Share of hands free (not hungry, sick or lost) to a repair multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Works|Repair")
	FDAPlightCurve FreeHandsToRepair = FDAPlightCurve(0.3f, 1.f, 0.f, 1.f, EDAPlightEase::EaseIn);

	/** Condition to works pressure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Works")
	FDAPlightCurve ConditionToPressure = FDAPlightCurve(0.75f, 0.15f, 0.f, 1.f, EDAPlightEase::Smooth);

	/** Founding condition range: each village starts somewhere in it (seeded by its region), so some begin run-down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Works", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FoundingConditionLow = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Works", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FoundingConditionHigh = 1.f;

	/** Read the placed public works' integrity where a village has any, instead of the model above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Works")
	bool bUsePlacedPublicWorks = true;
};

USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightRaidRules
{
	GENERATED_BODY()

	/** Days of food held per person to how tempting the village is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Raiders|Heat")
	FDAPlightCurve StoreDaysToLure = FDAPlightCurve(1.f, 8.f, 0.3f, 1.4f, EDAPlightEase::EaseOut);

	/** Kilometres to the nearest town, hold or city to a multiplier: lonely villages are easy marks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Raiders|Heat")
	FDAPlightCurve IsolationKmToMultiplier = FDAPlightCurve(0.3f, 3.f, 0.5f, 1.6f, EDAPlightEase::Smooth);

	/** Soldiers per ten people to a multiplier: a watch keeps them off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Raiders|Heat")
	FDAPlightCurve WatchToMultiplier = FDAPlightCurve(0.f, 3.f, 1.2f, 0.15f, EDAPlightEase::EaseOut);

	/** Bandits seen near the village to a multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Raiders|Heat")
	FDAPlightCurve BanditsNearbyToMultiplier = FDAPlightCurve(0.f, 6.f, 1.f, 2.5f, EDAPlightEase::EaseOut);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Raiders|Heat")
	FDAPlightSeasons SeasonHeat = FDAPlightSeasons(0.8f, 0.9f, 1.25f, 1.15f);

	/** Heat (0..1) gained per day at a multiplier of 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Raiders|Heat", meta = (ClampMin = "0.0"))
	float HeatPerDay = 0.0075f;

	/** Heat to the chance per day of a raid. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Raiders|Raids")
	FDAPlightCurve HeatToRaidChance = FDAPlightCurve(0.35f, 1.f, 0.f, 0.12f, EDAPlightEase::EaseIn);

	/** Heat at the moment of a raid to the pressure it leaves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Raiders|Raids")
	FDAPlightCurve HeatToRaidPressure = FDAPlightCurve(0.35f, 1.f, 0.45f, 1.f, EDAPlightEase::Smooth);

	/** Raid pressure to the share of the village's food carried off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Raiders|Raids")
	FDAPlightCurve PressureToFoodTaken = FDAPlightCurve(0.3f, 1.f, 0.05f, 0.35f, EDAPlightEase::Smooth);

	/** Share of heat a raid burns off (they got what they came for). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Raiders|Raids", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeatSpentByRaid = 0.75f;

	/** How fast raid pressure eases, per day, by soldiers per ten people. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Raiders")
	FDAPlightCurve WatchToEasePerDay = FDAPlightCurve(0.f, 3.f, 0.06f, 0.3f, EDAPlightEase::EaseOut);
};

USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightWildlifeRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Heat")
	FDAPlightSeasons SeasonHeat = FDAPlightSeasons(0.9f, 0.6f, 1.f, 1.6f);

	/** Kilometres to the nearest larger settlement to a multiplier: the wilds come closer to lonely places. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Heat")
	FDAPlightCurve IsolationKmToMultiplier = FDAPlightCurve(0.3f, 3.f, 0.6f, 1.5f, EDAPlightEase::Smooth);

	/** Beasts seen near the village to a multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Heat")
	FDAPlightCurve BeastsNearbyToMultiplier = FDAPlightCurve(0.f, 8.f, 1.f, 2.2f, EDAPlightEase::EaseOut);

	/** Hunger level to a multiplier: hungry people go further into the woods, and the woods notice. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Heat")
	FDAPlightCurve HungerToMultiplier = FDAPlightCurve(0.f, 0.8f, 1.f, 1.6f, EDAPlightEase::Linear);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Heat", meta = (ClampMin = "0.0"))
	float HeatPerDay = 0.01f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Attacks")
	FDAPlightCurve HeatToAttackChance = FDAPlightCurve(0.3f, 1.f, 0.f, 0.1f, EDAPlightEase::EaseIn);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Attacks")
	FDAPlightCurve HeatToAttackPressure = FDAPlightCurve(0.3f, 1.f, 0.35f, 0.9f, EDAPlightEase::Smooth);

	/** Attack pressure to how much people's sense of safety drops. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Attacks")
	FDAPlightCurve PressureToFear = FDAPlightCurve(0.2f, 1.f, 0.05f, 0.45f, EDAPlightEase::Smooth);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Attacks", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeatSpentByAttack = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife", meta = (ClampMin = "0.0"))
	float EasePerDay = 0.12f;
};

USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightLabourRules
{
	GENERATED_BODY()

	/** Share of hands missing (founders dead or gone, plus the sick weighted below) to labour pressure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour")
	FDAPlightCurve MissingShareToPressure = FDAPlightCurve(0.05f, 0.5f, 0.f, 1.f, EDAPlightEase::Smooth);

	/** How much one sick person counts as a missing hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SickCountsAs = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Labour")
	FDAPlightResponse Response = FDAPlightResponse(0.6f, 0.3f);
};

/** How the causes add up to one wellbeing, and where the bands are. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightWellbeingRules
{
	GENERATED_BODY()

	/**
	 * How much each cause can hurt on its own (Famine, Sickness, Blight, BrokenWorks, Raiders, Wildlife, LostLabour).
	 * Causes combine as 1 - product(1 - weight x pressure): two troubles are worse than one, never more than everything.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing", EditFixedSize)
	TArray<float> CauseWeights = {0.85f, 0.7f, 0.45f, 0.4f, 0.6f, 0.4f, 0.55f};

	/** How fast wellbeing falls toward what the troubles say, per day. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing", meta = (ClampMin = "0.0"))
	float DeclinePerDay = 0.35f;

	/** How fast it recovers, per day, before scarring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing", meta = (ClampMin = "0.0"))
	float RecoveryPerDay = 0.12f;

	/** Scar (0..1, how much the village has suffered lately) to a recovery multiplier: hard times leave a village slow to mend. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing")
	FDAPlightCurve ScarToRecovery = FDAPlightCurve(0.f, 1.f, 1.f, 0.35f, EDAPlightEase::EaseOut);

	/** Scar gained per day by distress (1 - wellbeing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing", meta = (ClampMin = "0.0"))
	float ScarPerDistressDay = 0.08f;

	/** Days for scar to halve. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing", meta = (ClampMin = "1.0"))
	float ScarHalfLifeDays = 40.f;

	/** Band thresholds (wellbeing at or above). Healthy is the line a plea goes out below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing|Bands", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ThrivingAt = 0.88f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing|Bands", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HealthyAt = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing|Bands", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StrainedAt = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing|Bands", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StrugglingAt = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing|Bands", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DesperateAt = 0.2f;

	/** A village counts as recovered once wellbeing climbs back over HealthyAt plus this (so it doesn't flicker in and out). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wellbeing|Bands", meta = (ClampMin = "0.0", ClampMax = "0.3"))
	float RecoveryMargin = 0.04f;
};

/** What one cause asks of players. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightAsk
{
	GENERATED_BODY()

	/** Hunt instead of deliver: raiders and beasts are culled, not fed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ask")
	bool bHunt = false;

	/**
	 * Deliver: items that answer this cause, best first (the first one a village can use is asked for). Famine with none
	 * listed asks for the food the village's own people eat. Hunt: enemy IDs that count.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ask")
	TArray<FName> Ids;

	/** Severity (0..1) to units asked per living person (deliver) or kills (hunt, per village, not per person). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ask")
	FDAPlightCurve SeverityToAmount = FDAPlightCurve(0.f, 1.f, 0.5f, 3.f, EDAPlightEase::Smooth);

	/** Severity to sim hours before the plea is too late: the worse it is, the less time there is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ask")
	FDAPlightCurve SeverityToDeadlineHours = FDAPlightCurve(0.f, 1.f, 120.f, 30.f, EDAPlightEase::EaseOut);

	/** How much of the need one delivery answers, to its relief: diminishing, so the first loads matter most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ask")
	FDAPlightCurve ShareMetToRelief = FDAPlightCurve(0.f, 1.f, 0.f, 0.8f, EDAPlightEase::EaseOut);
};

/** Pleas: when a village asks, how big the asks are and who it trusts with them. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightPleaRules
{
	GENERATED_BODY()

	/** A cause is asked about once its pressure reaches this and the village is below healthy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pleas", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AskAtPressure = 0.3f;

	/** Most pleas one village has out at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pleas", meta = (ClampMin = "0", UIMax = "8"))
	int32 MaxPleasPerVillage = 3;

	/**
	 * A large need is split into parts so several players can each take one, and one player can bring part of it. The
	 * most units (or kills) one part asks for.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pleas", meta = (ClampMin = "1"))
	int32 MaxUnitsPerPart = 12;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pleas", meta = (ClampMin = "1", UIMax = "8"))
	int32 MaxPartsPerPlea = 4;

	/** Pleas at or above this severity go only to players the village trusts (welcome Trusted). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pleas", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TrustedOnlyAtSeverity = 0.85f;

	/** Coins a village offers per unit (or kill), by severity, before what the giver can spare. 0 = help for nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pleas")
	FDAPlightCurve SeverityToCoinsPerUnit = FDAPlightCurve(0.f, 1.f, 2.f, 6.f, EDAPlightEase::Linear);

	/** Most of the giver's purse one plea may reserve: a starving village can't pay much. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pleas", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxPurseShare = 0.4f;

	/** Per cause, in EDAPlightCause order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pleas", EditFixedSize)
	TArray<FDAPlightAsk> Asks;

	FDAPlightPleaRules();
};

/** What each deed is worth, how standing fades and spreads, and what it opens or closes. Never a price. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightStandingRules
{
	GENERATED_BODY()

	/** Severity of the plea to the most standing relieving it can earn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Relief")
	FDAPlightCurve SeverityToRelief = FDAPlightCurve(0.f, 1.f, 3.f, 22.f, EDAPlightEase::EaseIn);

	/** Share of the whole need this player met to the share of that standing earned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Relief")
	FDAPlightCurve ShareMetToCredit = FDAPlightCurve(0.f, 1.f, 0.f, 1.f, EDAPlightEase::EaseOut);

	/** Share of the deadline left when they delivered to a multiplier: help in time counts more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Relief")
	FDAPlightCurve TimeLeftToMultiplier = FDAPlightCurve(0.f, 1.f, 0.6f, 1.25f, EDAPlightEase::Smooth);

	/** Reward taken over the worth of what was given to a multiplier: help for nothing counts most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Relief")
	FDAPlightCurve PayRatioToMultiplier = FDAPlightCurve(0.f, 1.5f, 1.5f, 0.6f, EDAPlightEase::Smooth);

	/** Earlier help to the same village by the same player to a multiplier: each new kindness counts a little less. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Relief")
	FDAPlightCurve PriorHelpToMultiplier = FDAPlightCurve(0.f, 10.f, 1.f, 0.45f, EDAPlightEase::EaseOut);

	/** Share met below this is PartlyRelieved (for memories and the deed name); the curve above still decides the standing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Relief", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RelievedAtShare = 0.5f;

	/** Severity to the standing lost for walking past (scaled by presence below). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Ignored")
	FDAPlightCurve SeverityToIgnored = FDAPlightCurve(0.3f, 1.f, 0.f, -7.f, EDAPlightEase::EaseIn);

	/** Sim hours spent in the village while it begged to how much of that counts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Ignored")
	FDAPlightCurve PresenceHoursToBlame = FDAPlightCurve(1.f, 24.f, 0.f, 1.f, EDAPlightEase::Smooth);

	/** Severity to the standing lost for taking a plea and dropping it or letting it run out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Abandoned")
	FDAPlightCurve SeverityToAbandoned = FDAPlightCurve(0.f, 1.f, -3.f, -16.f, EDAPlightEase::Smooth);

	/** How far over the fair price they sold, as a ratio (1 = fair), to standing lost per unit at full severity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Profiteered")
	FDAPlightCurve MarkupToLossPerUnit = FDAPlightCurve(1.3f, 4.f, 0.f, -1.5f, EDAPlightEase::Smooth);

	/** Severity to a multiplier on profiteering: gouging the desperate is worse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Profiteered")
	FDAPlightCurve SeverityToGougeMultiplier = FDAPlightCurve(0.f, 1.f, 0.3f, 1.5f, EDAPlightEase::Smooth);

	/** Most standing one sale can cost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Profiteered", meta = (ClampMax = "0.0"))
	float MaxLossPerSale = -18.f;

	/** Days for standing to fade halfway back to nothing. People forget, slowly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Fading", meta = (ClampMin = "1.0"))
	float HalfLifeDays = 60.f;

	/** Share of a village's change that its faction feels as well. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Faction", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FactionShare = 0.25f;

	/** How much faction standing counts toward a village's welcome, beside the village's own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Faction", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FactionWeightInWelcome = 0.35f;

	/** Welcome thresholds on combined standing (-100..100). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Welcome")
	float ShunnedBelow = -35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Welcome")
	float WaryBelow = -10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Welcome")
	float WelcomeAt = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Welcome")
	float TrustedAt = 35.f;

	/** Shunned players can't buy from or sell to the village's people (same prices for everyone who can). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Standing|Welcome")
	bool bShunnedCannotTrade = true;
};

/** How word of a deed travels to other villages. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightGossipRules
{
	GENERATED_BODY()

	/** How far word travels in a sim day, in km. Pedlars, carters and pilgrims. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gossip", meta = (ClampMin = "0.1"))
	float KmPerDay = 1.5f;

	/** Distance to strength when it arrives. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gossip")
	FDAPlightCurve KmToStrength = FDAPlightCurve(0.f, 8.f, 1.f, 0.1f, EDAPlightEase::Smooth);

	/** Days since the deed to a multiplier: old news is weak news. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gossip")
	FDAPlightCurve AgeDaysToStrength = FDAPlightCurve(0.f, 20.f, 1.f, 0.2f, EDAPlightEase::Smooth);

	/** Same faction to a multiplier on strength (1) and a different faction (this value): news travels best among kin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gossip", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OtherFactionStrength = 0.55f;

	/** A village hears nothing below this strength. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gossip", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinStrength = 0.08f;

	/** Share of the deed's standing a village that hears of it gives, times strength. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gossip", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float EchoShare = 0.45f;

	/** Strength to the share of a village's people who pick up the story as a rumour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gossip")
	FDAPlightCurve StrengthToTellers = FDAPlightCurve(0.f, 1.f, 0.05f, 0.4f, EDAPlightEase::Smooth);

	/** Strength to how sure those people are of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gossip")
	FDAPlightCurve StrengthToConfidence = FDAPlightCurve(0.f, 1.f, 0.2f, 0.75f, EDAPlightEase::Linear);

	/** A story nobody has passed on for this long is dropped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gossip", meta = (ClampMin = "1.0"))
	float MaxStoryDays = 30.f;
};

/** Every plight rule. Project Settings > DarkAge Village Plight edits these. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPlightRules
{
	GENERATED_BODY()

	/** Seed for outbreaks, raids and attacks. Same world, same seed, same story. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	int32 Seed = 20261224;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	FDAPlightFamineRules Famine;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	FDAPlightSicknessRules Sickness;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	FDAPlightBlightRules Blight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	FDAPlightWorksRules Works;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	FDAPlightRaidRules Raids;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	FDAPlightWildlifeRules Wildlife;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	FDAPlightLabourRules Labour;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	FDAPlightWellbeingRules Wellbeing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	FDAPlightPleaRules Pleas;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	FDAPlightStandingRules Standing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	FDAPlightGossipRules Gossip;

	/** The world reacts: raids carry off food, the sick take to bed, beasts frighten people. Off = plight is only a reading. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plight")
	bool bEffectsOnWorld = true;
};

/** One settlement's plight as Blueprints and the admin suite see it. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAVillagePlightView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Plight")
	FName Region;

	UPROPERTY(BlueprintReadOnly, Category = "Plight")
	float Wellbeing = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Plight")
	EDAPlightBand Band = EDAPlightBand::Healthy;

	/** The worst trouble right now. */
	UPROPERTY(BlueprintReadOnly, Category = "Plight")
	EDAPlightCause WorstCause = EDAPlightCause::Famine;

	/** Pressure per cause, in EDAPlightCause order, 0..1. */
	UPROPERTY(BlueprintReadOnly, Category = "Plight")
	TArray<float> Pressures;

	UPROPERTY(BlueprintReadOnly, Category = "Plight")
	float SickShare = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Plight")
	float WorksCondition = 1.f;

	/** Times it has fallen below healthy, and climbed back. */
	UPROPERTY(BlueprintReadOnly, Category = "Plight")
	int32 Episodes = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Plight")
	int32 Recoveries = 0;
};
