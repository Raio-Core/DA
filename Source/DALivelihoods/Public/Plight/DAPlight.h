// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Plight/DAPlightTypes.h"
#include "Templates/Function.h"
#include "VillageHealth/DAVillageHealthTypes.h"

/**
 * The plight rules as plain C++: one settlement's troubles stepped day by day from what the simulation holds, the pleas
 * they turn into, what each deed is worth, a per-player standing ledger and the stories that carry deeds to other
 * villages. No UObject, actor or world, so the year test and the server run the same code. See DAPlightTypes.h.
 */

constexpr int32 DAPlightCauseCount = static_cast<int32>(EDAPlightCause::Count);

/** What a day of one settlement looked like. Filled by the server (UDAVillagePlightSubsystem) or the year test. */
struct DALIVELIHOODS_API FDAPlightInputs
{
	/** People, hunger, grain, plots, deaths, crimes and Rootrot, as village health counts them. */
	FDAVillageHealthInputs Health;
	/** Village health's levels for the same counts (Hunger and Rootrot are read from here). */
	FDAVillageHealth Levels;
	/** People the settlement was founded with. */
	int32 Founded = 0;
	int32 Homes = 0;
	int32 Soldiers = 0;
	/** Food units held by the region's living people. */
	int64 FoodHeld = 0;
	/** Fields that rotted unharvested lately. */
	int32 RottedPlots = 0;
	/** 0 spring .. 3 winter. */
	int32 SeasonIndex = 0;
	/** 0 (mild) .. 1 (storms, frost). */
	float WeatherSeverity = 0.f;
	/** Kilometres to the nearest town, hold or city (0 when it is one). */
	float IsolationKm = 0.f;
	/** Average integrity (0..1) of the placed public works serving the region, or below 0 when it has none. */
	float PublicWorksCondition = -1.f;
	int32 BanditsNearby = 0;
	int32 BeastsNearby = 0;
};

/** One settlement's plight. Saved. Changed only by FDAPlightMath. */
struct DALIVELIHOODS_API FDAVillagePlight
{
	FName Region;
	FName Faction;
	FVector Centre = FVector::ZeroVector;

	float Pressure[DAPlightCauseCount] = {};
	float Wellbeing = 1.f;
	float Scar = 0.f;

	float SickShare = 0.f;
	float ImmuneShare = 0.f;
	float RaidHeat = 0.f;
	float BeastHeat = 0.f;
	float WorksCondition = 1.f;

	/** Below healthy now, and since when (sim seconds; -1 when not). */
	bool bDistressed = false;
	double DistressSince = -1.0;
	/** Lowest wellbeing in the current or last episode. */
	float LowestWellbeing = 1.f;
	int32 Episodes = 0;
	int32 Recoveries = 0;

	/** Days stepped since founding: the day index for rolls. */
	int64 Day = 0;
	bool bSeeded = false;

	EDAPlightBand GetBand(const FDAPlightWellbeingRules& Rules) const;
	EDAPlightCause GetWorstCause() const;
	float GetPressure(EDAPlightCause Cause) const { return Pressure[static_cast<int32>(Cause)]; }
	FDAVillagePlightView MakeView(const FDAPlightWellbeingRules& Rules) const;
};

/** What a day did, for the world to act on and the year test to count. */
struct DALIVELIHOODS_API FDAPlightDayResult
{
	bool bOutbreak = false;
	bool bRaid = false;
	bool bBeastAttack = false;
	/** Fell below healthy today / climbed back over it today. */
	bool bFellIntoDistress = false;
	bool bRecovered = false;
	/** Share of the region's food raiders carried off today (0 when no raid or effects are off). */
	float FoodTakenShare = 0.f;
	/** Rest drained from each sick person today (applied to that share of the living). */
	float RestDrain = 0.f;
	/** How much people's safety drops after a beast attack today. */
	float FearDrop = 0.f;
};

/** One ask a village puts out: a plea part, before it becomes a quest. */
struct DALIVELIHOODS_API FDAPlightPlea
{
	FName Region;
	EDAPlightCause Cause = EDAPlightCause::Famine;
	bool bHunt = false;
	/** Deliver: the item. */
	FName ItemId;
	/** Hunt: what counts. */
	TArray<FName> EnemyIds;
	/** Units (or kills) this part asks for. */
	int32 Amount = 0;
	/** Units the whole need comes to, across every part. */
	int32 TotalNeed = 0;
	/** 0-based part number and how many parts the need was split into. */
	int32 Part = 0;
	int32 Parts = 1;
	/** 0..1: how bad this cause is here, now. */
	float Severity = 0.f;
	float DeadlineHours = 0.f;
	int64 CoinsPerUnit = 0;
	/** Only Trusted players may take it. */
	bool bTrustedOnly = false;
};

/** Everything a deed's worth depends on. */
struct DALIVELIHOODS_API FDAPlightDeedContext
{
	EDAPlightDeed Deed = EDAPlightDeed::Relieved;
	float Severity = 0.f;
	/** Relief: share of the whole need met by this player's delivery. */
	float ShareMet = 0.f;
	/** Relief: share of the deadline left when they delivered. */
	float TimeLeftShare = 0.f;
	/** Relief: reward coins taken over the market worth of what was given (0 = for nothing). */
	float PayRatio = 0.f;
	/** Relief: times they helped this village before. */
	int32 PriorHelps = 0;
	/** Ignored: sim hours they spent in the village while it begged. */
	float PresenceHours = 0.f;
	/** Profiteered: unit price over the fair price, and units sold. */
	float Markup = 1.f;
	int32 Units = 0;
};

/** The day step, pleas and deed values. */
struct DALIVELIHOODS_API FDAPlightMath
{
	/** Seeds a new settlement's state (works condition, from its region) the first time it is seen. */
	static void Found(FDAVillagePlight& State, FName Region, FName Faction, const FVector& Centre, int32 WorldSeed, const FDAPlightRules& Rules);

	/** Steps one settlement by DtDays (normally 1). Deterministic: the same state, inputs, seed and day give the same day. */
	static FDAPlightDayResult Step(FDAVillagePlight& State, const FDAPlightInputs& In, const FDAPlightRules& Rules, double DtDays, double NowSimSeconds);

	/** Folds causes into one distress (0..1): 1 - product(1 - weight x pressure). */
	static float CombineDistress(const float (&Pressures)[DAPlightCauseCount], const FDAPlightWellbeingRules& Rules);

	/**
	 * The pleas a settlement puts out now, worst first, at most MaxPleasPerVillage causes, each split into parts.
	 * FoodItem is what its people eat (for a famine plea with no item listed). FindItem says whether an item exists.
	 */
	static void BuildPleas(const FDAVillagePlight& State, int32 Living, FName FoodItem, const FDAPlightRules& Rules,
		TFunctionRef<bool(FName ItemId)> ItemExists, TArray<FDAPlightPlea>& OutPleas);

	/** Severity of a cause right now: its pressure, weighted by how far below healthy the village is. 0..1. */
	static float Severity(const FDAVillagePlight& State, EDAPlightCause Cause, const FDAPlightRules& Rules);

	/** A plea part was answered: ShareMet of the whole need. Eases the cause (sick get better, heat drops, works mended...). */
	static void ApplyRelief(FDAVillagePlight& State, EDAPlightCause Cause, float ShareMet, const FDAPlightRules& Rules);

	/** Standing change for a deed (positive or negative), before echoes and fading. */
	static float DeedStanding(const FDAPlightDeedContext& Context, const FDAPlightStandingRules& Rules);

	/**
	 * Weather severity (0 mild .. 1 storms and frost) for a day when no weather system answers: the season's usual, with a
	 * day-to-day wobble from the seed. The same for every settlement on the same day.
	 */
	static float SeasonalWeather(int32 Seed, int64 Day, int32 SeasonIndex);

	/** Uniform [0,1) from (seed, region, day, salt): the only randomness in plight. */
	static float Roll(int32 Seed, FName Region, int64 Day, uint32 Salt);

	static const TCHAR* CauseName(EDAPlightCause Cause);
	static const TCHAR* BandName(EDAPlightBand Band);
};

/**
 * Who stands where with whom: per player, per village and per faction, -100..100, fading toward nothing. Plain data, saved.
 * Prices never read it; access, pleas offered, greetings and gossip do.
 */
struct DALIVELIHOODS_API FDAPlightStandingLedger
{
	struct FEntry
	{
		float Standing = 0.f;
		/** Help given here, for diminishing returns. */
		int32 Helps = 0;
	};

	/** Player key -> region -> entry. */
	TMap<FName, TMap<FName, FEntry>> Villages;
	/** Player key -> faction -> standing. */
	TMap<FName, TMap<FName, float>> Factions;

	/** Adds Delta with the village and FactionShare of it with its faction. Clamped to -100..100. */
	void Add(FName Player, FName Region, FName Faction, float Delta, const FDAPlightStandingRules& Rules);
	void NoteHelp(FName Player, FName Region);

	float GetVillage(FName Player, FName Region) const;
	float GetFaction(FName Player, FName Faction) const;
	int32 GetHelps(FName Player, FName Region) const;

	/** The village's own standing, plus FactionWeightInWelcome of the faction's. */
	float GetCombined(FName Player, FName Region, FName Faction, const FDAPlightStandingRules& Rules) const;
	EDAPlightWelcome GetWelcome(FName Player, FName Region, FName Faction, const FDAPlightStandingRules& Rules) const;

	/** Fades everything toward 0 over DtDays (HalfLifeDays) and drops entries that are nearly nothing. */
	void Fade(double DtDays, const FDAPlightStandingRules& Rules);

	static EDAPlightWelcome WelcomeFor(float Combined, const FDAPlightStandingRules& Rules);
};

/** A deed on its way to other villages. Saved. */
struct DALIVELIHOODS_API FDAPlightStory
{
	/** The NPC simulation's fact for the deed (0 if none was recorded, e.g. in the year test). */
	int64 FactId = 0;
	FName Player;
	/** The player as NPC memories know them. */
	FDAPersonRef Person;
	FName OriginRegion;
	FName OriginFaction;
	FVector Origin = FVector::ZeroVector;
	EDAPlightDeed Deed = EDAPlightDeed::Relieved;
	/** The standing the origin village gave for it. */
	float Standing = 0.f;
	/** Severity, for the rumour's size. */
	float Severity = 0.f;
	double StartSimTime = 0.0;
	/** Villages it has already reached (the origin included). */
	TArray<FName> Reached;
};

/** One village a story reaches, and how strongly. */
struct DALIVELIHOODS_API FDAPlightEcho
{
	int32 StoryIndex = INDEX_NONE;
	FName Region;
	float Strength = 0.f;
};

/** A known settlement, for gossip distances. */
struct DALIVELIHOODS_API FDAPlightPlace
{
	FName Region;
	FName Faction;
	FVector Centre = FVector::ZeroVector;
};

struct DALIVELIHOODS_API FDAPlightGossip
{
	/**
	 * Villages each story reaches by now (travel time = distance / KmPerDay), with their strength, nearest first per story.
	 * Marks them reached (so each hears a story once) and drops stories past MaxStoryDays or reached everywhere.
	 */
	static void Advance(TArray<FDAPlightStory>& Stories, const TArray<FDAPlightPlace>& Places, double NowSimSeconds,
		const FDAPlightGossipRules& Rules, TArray<FDAPlightEcho>& OutEchoes);

	/** How strongly a story is heard at a place this far away, this many days after the deed (before MinStrength). */
	static float Strength(float Km, float AgeDays, bool bSameFaction, const FDAPlightGossipRules& Rules);
};

/** A plea part that is on a quest board or in a player's log. Saved. */
struct DALIVELIHOODS_API FDAPlightPleaRecord
{
	int64 QuestId = 0;
	FDAPlightPlea Plea;
	FDANpcId Giver;
	double PostedSimTime = 0.0;
	double ExpiresSimTime = 0.0;
	/** Players who took it (several may take one hunt). */
	TArray<FName> TakenBy;
};

/** One player in one village during its current trouble: how long they were there and whether they helped. Saved. */
struct DALIVELIHOODS_API FDAPlightPresence
{
	FName Region;
	FName Player;
	FDAPersonRef Person;
	float Hours = 0.f;
	bool bHelped = false;
	/** Worst severity seen while they were there, for blame. */
	float WorstSeverity = 0.f;
};

/** What a village's people thought an item was worth before its trouble: the fair price a sale is judged against. Saved. */
struct DALIVELIHOODS_API FDAPlightFairPrice
{
	FName Region;
	FName ItemId;
	double Price = 0.0;
};

/** Everything plight saves, as one plain block. */
struct DALIVELIHOODS_API FDAPlightSaveState
{
	TArray<FDAVillagePlight> Plights;
	FDAPlightStandingLedger Standing;
	TArray<FDAPlightStory> Stories;
	TArray<FDAPlightPleaRecord> Pleas;
	TArray<FDAPlightPresence> Presence;
	TArray<FDAPlightFairPrice> FairPrices;
	double LastDaySimTime = -1.0;
	/** Food units raiders have carried off since the world began: what left the economy that way. */
	int64 FoodCarriedOff = 0;
};

/** The NPC memory kind a deed becomes. */
DALIVELIHOODS_API EDAFactKind DAPlightFactKind(EDAPlightDeed Deed);
