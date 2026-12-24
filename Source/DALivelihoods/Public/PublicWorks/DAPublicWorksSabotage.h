// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DAInfamyTypes.h"
#include "PublicWorks/DAPublicWorksTypes.h"
#include "Templates/Function.h"
#include "World/DAWeather.h"
#include "Zones/DAZoneRiskTypes.h"
#include "DAPublicWorksSabotage.generated.h"

enum class EDAArmourClass : uint8;

/**
 * Sabotage of public works outside sieges. See Docs/TDD/17-Public-Works.md, "Sabotage".
 *
 * Every choice here is a designer option: which kinds of sabotage exist, on which works, where they are allowed, how
 * the law treats them, and every weight of the two contests that decide how well it went and who saw. Nothing is a
 * flat chance. Plain data and pure rules; the subsystem gathers the scene on the server.
 */

/** What a saboteur does to a work. Add new kinds at the end (saves and settings key off the order). */
UENUM(BlueprintType)
enum class EDAPublicWorkSabotageKind : uint8
{
	/** Break it: integrity lost now, loud. A repair round opens like any damage. */
	Smash,
	/** Carry off materials or coin already given toward an open repair. The line asks again. */
	StealMaterials,
	/** Foul it (a well by default): it stops working for a while and villagers feel unsafe. Quiet. Needs a poison. */
	Poison,
	/** Saw, chisel or undermine where it doesn't show: wear and floods hit it harder until villagers find it. */
	WeakenSupports,
	/** Pull planks, jam the wheel, fill the trench: it stops working for some world hours. No integrity lost. */
	Jam,
};

inline constexpr int32 DANumPublicWorkSabotageKinds = 5;

/** What a work is mostly made of. Harder materials resist smashing and weakening. Auto = the kind's usual material. */
UENUM(BlueprintType)
enum class EDAPublicWorkMaterial : uint8
{
	Auto,
	Timber,
	Stone,
	Earthwork,
	Iron,
};

/** How the law treats sabotage in a place. */
UENUM(BlueprintType)
enum class EDAPublicWorkSabotageAccess : uint8
{
	/** Not allowed at all: the server refuses to start. */
	Forbidden,
	/** Allowed, and a crime when seen: infamy (through the justice hook), faction standing, the village remembers. */
	Crime,
	/** Allowed and no crime (lawless wilds, your own guild's works, a declared siege). Standing still moves by its scale. */
	Lawful,
};

/** Which crime a kind of sabotage counts as when it reaches the law. The justice system maps these to its own kinds. */
UENUM(BlueprintType)
enum class EDAPublicWorkSabotageCrime : uint8
{
	Vandalism,
	Theft,
	Poisoning,
	/** Hidden damage meant to fail later. */
	Sabotage,
};

/** Who saw. */
UENUM(BlueprintType)
enum class EDAPublicWorkSabotageDetection : uint8
{
	/** Nobody noticed. The work still shows what was done to it (except hidden weakening). */
	Unseen,
	/** Someone saw something but could not say who. The village grows wary; no name reaches the law. */
	Noticed,
	/** Seen and recognised: a crime with a name on it. */
	Identified,
};

/** What a sabotage request came to. Everything but Started and Done changed nothing. */
UENUM(BlueprintType)
enum class EDAPublicWorkSabotageResult : uint8
{
	/** The attempt began; stay in reach until it finishes. */
	Started,
	/** The attempt finished (see the outcome). */
	Done,
	Disabled,
	UnknownWork,
	/** The law here forbids it (zone tier, faction land, or the site is set immune). */
	Forbidden,
	/** That kind of sabotage is switched off. */
	KindDisabled,
	/** That kind can't be done to this kind of work. */
	WrongWorkKind,
	/** Nothing to take (no open repair, or nothing given yet), or nothing left to break. */
	NothingToDo,
	MissingTool,
	/** Poison needs a poison item in your bags. */
	MissingPoison,
	/** No room in your bags for what you would carry off. */
	NoRoom,
	OutOfRange,
	NotSaved,
	TooFrequent,
	/** Already busy with another attempt. */
	Busy,
	/** You moved away, died or logged off before it finished. */
	Cancelled,
	/** This work has taken as much sabotage harm as the rules allow today. */
	DailyLimit,
	ServerError,
};

DALIVELIHOODS_API const TCHAR* LexToString(EDAPublicWorkSabotageKind Kind);
DALIVELIHOODS_API const TCHAR* LexToString(EDAPublicWorkSabotageResult Result);
DALIVELIHOODS_API const TCHAR* LexToString(EDAPublicWorkSabotageDetection Detection);

/** A skill that counts in one side of a contest: Points at full mastery, scaled smoothly by level. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkSabotageSkill
{
	GENERATED_BODY()

	FDAPublicWorkSabotageSkill() = default;
	FDAPublicWorkSabotageSkill(FName InSkillId, float InPoints) : SkillId(InSkillId), Points(InPoints) {}

	/** A skill ID from the skill catalog. A skill the player doesn't have counts as level 1 (no points). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sabotage")
	FName SkillId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sabotage", meta = (ClampMin = "0.0"))
	float Points = 1.f;
};

/**
 * A tool (or poison) that helps one kind. The best one in the saboteur's bags counts in full; each further one adds a
 * little less (smooth). Consumed tools (poisons) use up one unit of the best one per attempt.
 */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkSabotageTool
{
	GENERATED_BODY()

	FDAPublicWorkSabotageTool() = default;
	FDAPublicWorkSabotageTool(FName InItemId, float InPoints, float InPotency = 1.f, bool bInConsumed = false)
		: ItemId(InItemId), Points(InPoints), Potency(InPotency), bConsumed(bInConsumed)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sabotage")
	FName ItemId;

	/** Craft points this tool adds (a crowbar for prising, a saw for weakening). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sabotage", meta = (ClampMin = "0.0"))
	float Points = 1.f;

	/** Strength of a poison (scales how long and how hard it fouls). 1 = ordinary. Ignored for other kinds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sabotage", meta = (ClampMin = "0.0"))
	float Potency = 1.f;

	/** One unit is used up by each attempt (poisons, lamp oil). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sabotage")
	bool bConsumed = false;
};

/** One kind of sabotage, all its choices. Placeholder numbers until playtests. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkSabotageKindRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind")
	bool bEnabled = true;

	/** Works this kind can be done to. Empty = every kind of work. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind")
	TArray<EDAPublicWorkKind> WorkKinds;

	/** What the law calls it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind")
	EDAPublicWorkSabotageCrime Crime = EDAPublicWorkSabotageCrime::Vandalism;

	// ---- How well it goes (craft) ----

	/** Skills that make the work go well (knowing where a beam takes its load). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Craft")
	TArray<FDAPublicWorkSabotageSkill> CraftSkills;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Craft")
	TArray<FDAPublicWorkSabotageTool> Tools;

	/** Off = bare hands work too, at BareHandedPoints. Poison always needs one of its Tools (the poison). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Craft")
	bool bRequiresTool = false;

	/** Craft points with no tool at all (usually negative). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Craft")
	float BareHandedPoints = -1.f;

	/** How much the work's material and soundness resist this kind, 0..1 (smashing stone: 1; poisoning: 0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Craft", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HardnessWeight = 1.f;

	// ---- Who sees (stealth) ----

	/** Skills that keep the saboteur unseen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Stealth")
	TArray<FDAPublicWorkSabotageSkill> StealthSkills;

	/** How loud the act is, 0 silent .. 1 hammering. Rain and storms mask it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Noise = 0.5f;

	/** How plain the result is to anyone passing afterwards, 0..1 (a smashed bridge: 1; hidden weakening: 0). It wakes the village even unseen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Visibility = 1.f;

	// ---- Time ----

	/** Real seconds the attempt takes at no care. The saboteur must stay in reach. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Time", meta = (ClampMin = "0.5", Units = "s"))
	float BaseSeconds = 6.f;

	/** Extra share of time at full care (care 1 takes BaseSeconds x (1 + this)). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Time", meta = (ClampMin = "0.0"))
	float CareTimeScale = 1.5f;

	// ---- Effect ----

	/**
	 * Effect at full strength. Smash: integrity points. Steal: share of what is pledged (0..1). Poison: world days fouled
	 * at potency 1. Weaken: weakness units. Jam: world hours out of action.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Effect", meta = (ClampMin = "0.0"))
	float MaxEffect = 30.f;

	/** How harmful one full-strength attempt is, for the law and the village (1 = a smashed bridge). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Effect", meta = (ClampMin = "0.0"))
	float Severity = 1.f;

	// ---- Law and the village ----

	/** Infamy for a full-strength, identified attempt where the law is in force, before the place's scale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Law", meta = (ClampMin = "0.0"))
	float BaseInfamy = 40.f;

	/** Standing lost with the faction whose land it is, per unit of harm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Law", meta = (ClampMin = "0.0"))
	float LandStandingPerHarm = 4.f;

	/** Village alertness added per unit of harm once anyone knows (seen, or the result is plain to see). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Village", meta = (ClampMin = "0.0"))
	float AlertPerHarm = 1.f;

	/** Safety need lost by every villager of the region per unit of harm once they know. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Village", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SafetyPerHarm = 0.05f;

	/** Activities recorded with the skill system for a try (skills that list one of these learn from it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kind|Learning")
	TArray<FName> LearnActivities;

	bool AllowsWork(EDAPublicWorkKind WorkKind) const { return WorkKinds.Num() == 0 || WorkKinds.Contains(WorkKind); }
};

/** How the law treats sabotage in one zone tier. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkSabotagePlaceRule
{
	GENERATED_BODY()

	FDAPublicWorkSabotagePlaceRule() = default;
	FDAPublicWorkSabotagePlaceRule(EDAPublicWorkSabotageAccess InAccess, float InInfamyScale, float InStandingScale, float InWatchPoints)
		: Access(InAccess), InfamyScale(InInfamyScale), StandingScale(InStandingScale), WatchPoints(InWatchPoints)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Place")
	EDAPublicWorkSabotageAccess Access = EDAPublicWorkSabotageAccess::Crime;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Place", meta = (ClampMin = "0.0"))
	float InfamyScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Place", meta = (ClampMin = "0.0"))
	float StandingScale = 1.f;

	/** Watch points here (patrols, busy roads). Negative for lonely places. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Place")
	float WatchPoints = 0.f;

	/** Sabotage here never takes a work below this integrity (0 = all the way). Smashing stops at the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Place", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float IntegrityFloor = 0.f;
};

/** A faction's own law on its land, on top of the zone tier's. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkSabotageLandRule
{
	GENERATED_BODY()

	/** On = Access below replaces the zone tier's access in this faction's land. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land")
	bool bOverrideAccess = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land", meta = (EditCondition = "bOverrideAccess"))
	EDAPublicWorkSabotageAccess Access = EDAPublicWorkSabotageAccess::Crime;

	/** Multiplies the zone tier's infamy and standing scales here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land", meta = (ClampMin = "0.0"))
	float InfamyScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land", meta = (ClampMin = "0.0"))
	float StandingScale = 1.f;

	/** Extra watch points from this faction's patrols. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land")
	float WatchPoints = 0.f;

	/** Other factions that care about this faction's works being harmed: standing per unit of harm (negative = they reward it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Land")
	TMap<FName, float> OtherFactionStandingPerHarm;
};

/** A faction that cares about one kind of work anywhere (the Wellkeepers and wells): standing per unit of harm when it is sabotaged. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkSabotageCare
{
	GENERATED_BODY()

	FDAPublicWorkSabotageCare() = default;
	FDAPublicWorkSabotageCare(EDAPublicWorkKind InWorkKind, FName InFactionId, float InStandingPerHarm)
		: WorkKind(InWorkKind), FactionId(InFactionId), StandingPerHarm(InStandingPerHarm)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Care")
	EDAPublicWorkKind WorkKind = EDAPublicWorkKind::Well;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Care")
	FName FactionId;

	/** Standing lost per unit of harm (negative = they approve). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Care")
	float StandingPerHarm = 2.f;
};

/** How villagers deal with sabotaged works, each world day. Smooth in how many villagers the region has. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkSabotageRepairRules
{
	GENERATED_BODY()

	/** Villagers in a region that give about 63% of every villager-driven rate below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (ClampMin = "0.1"))
	float VillagerScale = 8.f;

	/** World hours of a jam villagers clear per world day at full strength. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (ClampMin = "0.0"))
	float JamClearHoursPerDay = 12.f;

	/** World days of poison villagers cleanse per world day (bailing, lime, a new rope). Potency slows it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (ClampMin = "0.0"))
	float PoisonCleanseDaysPerDay = 0.5f;

	/** Extra Safety lost per world day by villagers while their well is poisoned, at potency 1 (on top of a fouled well). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PoisonSafetyPerDay = 0.05f;

	// ---- Finding hidden weakening (a smooth daily chance, seeded per work and day so a replay finds the same) ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Discovery")
	float DiscoverBasePoints = -3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Discovery", meta = (ClampMin = "0.0"))
	float DiscoverVillagerPoints = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Discovery", meta = (ClampMin = "0.0"))
	float DiscoverAlertPoints = 1.5f;

	/** Bigger weakening is easier to spot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Discovery", meta = (ClampMin = "0.0"))
	float DiscoverSizePoints = 2.f;

	/** Works under repair are looked at closely. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Discovery", meta = (ClampMin = "0.0"))
	float DiscoverRepairingPoints = 1.f;

	/** Integrity taken off per weakness unit when found (they pull the cut timbers out), so a repair round opens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Discovery", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float FoundDamagePerWeakness = 4.f;

	// ---- Urgency ----

	/** Village funding toward a sabotaged work is multiplied by up to 1 + this while the village is upset about it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Urgency", meta = (ClampMin = "0.0"))
	float UrgencyFundingBoost = 1.f;

	/** Harm that gives about 63% of the boost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Urgency", meta = (ClampMin = "0.1"))
	float UrgencyScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair|Urgency", meta = (ClampMin = "0.1", Units = "Hours"))
	float UrgencyHalfLifeWorldHours = 72.f;
};

/** Every sabotage choice. Project Settings > Game > DarkAge Public Works Sabotage. Placeholder numbers until playtests. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAPublicWorkSabotageRules
{
	GENERATED_BODY()

	FDAPublicWorkSabotageRules();

	// ---- Where it is allowed ----

	/** Heartland: a crime that carries double, with town patrols. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access")
	FDAPublicWorkSabotagePlaceRule SafeZone;

	/** Borderland: a crime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access")
	FDAPublicWorkSabotagePlaceRule PartialZone;

	/** Wilds: no law, but the factions still remember. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access")
	FDAPublicWorkSabotagePlaceRule FullZone;

	/** Per faction whose land the work stands in (the region's dominant faction). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access")
	TMap<FName, FDAPublicWorkSabotageLandRule> FactionLand;

	/** On = members of the guild holding the work's territory use OwnerGuildAccess (it is theirs to pull down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access")
	bool bOwnerGuildRule = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access", meta = (EditCondition = "bOwnerGuildRule"))
	EDAPublicWorkSabotageAccess OwnerGuildAccess = EDAPublicWorkSabotageAccess::Lawful;

	/**
	 * On = while a siege is running at the work's territory, its fighters use ActiveSiegeAccess (it is an act of war, not
	 * a crime). Everyone else keeps the normal rules. Off = a running siege changes nothing here.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access")
	bool bActiveSiegeRule = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access", meta = (EditCondition = "bActiveSiegeRule"))
	EDAPublicWorkSabotageAccess ActiveSiegeAccess = EDAPublicWorkSabotageAccess::Lawful;

	/** On = an unseen attempt is still reported to the justice hook as an unseen crime (for rumours and inspection to find). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access")
	bool bReportUnseenCrimes = true;

	/** Standing moves by this share of the identified amount when only noticed, and unseen. 0 = only a name costs standing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NoticedStandingShare = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float UnseenStandingShare = 0.f;

	/** Factions that care about a kind of work wherever it stands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Access")
	TArray<FDAPublicWorkSabotageCare> FactionsWhoCare;

	// ---- Kinds ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kinds")
	FDAPublicWorkSabotageKindRules Smash;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kinds")
	FDAPublicWorkSabotageKindRules StealMaterials;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kinds")
	FDAPublicWorkSabotageKindRules Poison;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kinds")
	FDAPublicWorkSabotageKindRules WeakenSupports;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Kinds")
	FDAPublicWorkSabotageKindRules Jam;

	// ---- Skills ----

	/** Skill levels are read as mastery out of this (the skill system's top level). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Skills", meta = (ClampMin = "2"))
	int32 SkillLevelScale = 100;

	// ---- Craft: how well it goes ----

	/** Craft points at full care (slow and careful work goes better). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Craft", meta = (ClampMin = "0.0"))
	float CarePoints = 1.5f;

	/** Craft points lost working in full darkness (fumbling for the pegs); scaled by darkness. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Craft", meta = (ClampMin = "0.0"))
	float DarkWorkPoints = 1.f;

	/** Craft points lost in a storm (wet rope, numb hands), blended with the weather it is turning into. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Craft", meta = (ClampMin = "0.0"))
	float StormWorkPoints = 0.75f;

	/** Each tool after the best adds this share of its points, shrinking smoothly (0.5 = half, then a quarter ...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Craft", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ExtraToolShare = 0.25f;

	/** Base resistance of any work. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Hardness")
	float BaseHardness = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Hardness")
	float TimberHardness = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Hardness")
	float StoneHardness = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Hardness")
	float EarthworkHardness = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Hardness")
	float IronHardness = 3.f;

	/** Hardness at full integrity (a sound work resists; a ruin crumbles). Scaled by integrity / 100. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Hardness", meta = (ClampMin = "0.0"))
	float SoundnessHardness = 1.5f;

	/** Weakness already in the work takes this much hardness off per unit (smoothly saturating). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Hardness", meta = (ClampMin = "0.0"))
	float WeaknessSofteningPoints = 1.f;

	// ---- Stealth: the saboteur's side ----

	/** Points in full darkness; scaled by how dark it is (1 - light). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0"))
	float DarknessPoints = 2.f;

	/** How much a full moon high in the sky lights the night, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FullMoonLight = 0.3f;

	/** Lamps and windows near a village keep the night from being fully dark, 0..1, fading with distance from homes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VillageNightLight = 0.2f;

	/** How much each weather hides the saboteur and masks noise, 0..1 (scaled by WeatherPoints). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OvercastCover = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RainCover = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StormCover = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FogCover = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SnowCover = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0"))
	float WeatherPoints = 1.5f;

	/** Points at most for working far from anyone's home, approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0"))
	float RemotePoints = 1.5f;

	/** Distance from the nearest home that gives about 63% of RemotePoints (and fades village light). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "1.0", Units = "cm"))
	float RemoteScaleCm = 6000.f;

	/** Points for quiet, careful work at full care (care also costs exposure, see CareExposurePoints). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0"))
	float CareQuietPoints = 1.f;

	/** Noise of worn armour, 0..1 per piece by class. Summed, then soft-capped at 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ClothNoise = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LeatherNoise = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MailNoise = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PlateNoise = 0.5f;

	/** Points lost at full armour noise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Stealth", meta = (ClampMin = "0.0"))
	float GearNoisePoints = 1.5f;

	// ---- Watch: the village's side ----

	/** Every place has some eyes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch")
	float BaseWatch = 2.f;

	/** Anyone within this distance of the work counts (as a bystander, or a watcher if they guard). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0", Units = "cm"))
	float WatchRadiusCm = 2500.f;

	/** Points at most from guards and soldiers nearby, approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0"))
	float WatcherPoints = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.1"))
	float WatcherScale = 1.f;

	/** NPC archetype IDs containing any of these words count as watchers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch")
	TArray<FString> WatcherArchetypeWords;

	/** Points at most from ordinary people nearby, approached smoothly. Sleepers count for SleeperShare. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0"))
	float BystanderPoints = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.1"))
	float BystanderScale = 4.f;

	/** How much a resting (asleep or busy at home) villager counts as a bystander, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SleeperShare = 0.2f;

	/** Points at most from the region's alertness (recent sabotage there), approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0"))
	float AlertnessPoints = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.1"))
	float AlertnessScale = 2.f;

	/** World hours for a region's alertness to halve. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.1", Units = "Hours"))
	float AlertHalfLifeWorldHours = 48.f;

	/** Points from a work people tend: scaled by its condition (working 1, damaged 0.6, broken 0.1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0"))
	float UpkeepPoints = 1.f;

	/** Points while a repair is under way (workers on site). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0"))
	float RepairCrewPoints = 1.f;

	/** Points from the act's noise (kind's Noise, masked by weather). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0"))
	float NoisePoints = 2.f;

	/** Points from time spent at full care (longer work, longer exposed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0"))
	float CareExposurePoints = 1.f;

	/** Points from clumsy work (a weak craft result makes a mess people notice), scaled by 1 - effect strength. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0"))
	float ClumsyPoints = 1.f;

	/** Points per infamy tier above Clean: wanted faces are known faces. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0"))
	float InfamyTierPoints = 0.5f;

	/** Points at most from the saboteur's known record (sabotage they were named for), approached smoothly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.0"))
	float RecordPoints = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "0.1"))
	float RecordScale = 3.f;

	/** World hours for a known record to halve (the village forgets slowly). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Watch", meta = (ClampMin = "1.0", Units = "Hours"))
	float RecordHalfLifeWorldHours = 720.f;

	// ---- Curves ----

	/** How sharply the odds turn as a margin changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Curves", meta = (ClampMin = "0.05"))
	float Steepness = 1.f;

	/** Craft margin at which the effect is half of its kind's MaxEffect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Curves")
	float EffectMidpoint = 0.f;

	/** Random spread of the effect around the curve, as a share (0.15 = +/-15%). 0 = exact. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Curves", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float EffectSpread = 0.15f;

	/** Stealth margin where staying unseen is a coin toss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Curves")
	float UnseenMidpoint = 0.f;

	/** Stealth margin where being recognised is a coin toss; kept at or below UnseenMidpoint. Between sits "noticed". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Curves")
	float IdentifiedMidpoint = -1.5f;

	/** Nobody is perfect: at least this chance of being noticed, and never above MaxUnseen to stay unseen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Curves", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float MinNoticed = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contest|Curves", meta = (ClampMin = "0.5", ClampMax = "1.0"))
	float MaxUnseen = 0.98f;

	// ---- Stealing ----

	/** Most units (and coins) one theft carries off, from a novice to a master (mastery of the craft skills). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stealing", meta = (ClampMin = "1"))
	int32 NoviceMaxUnits = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stealing", meta = (ClampMin = "1"))
	int32 MasterMaxUnits = 40;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stealing", meta = (ClampMin = "0"))
	int64 NoviceMaxCoins = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stealing", meta = (ClampMin = "0"))
	int64 MasterMaxCoins = 300;

	/** Harm per unit (or per 10 coins) carried off, so theft weighs by what was taken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stealing", meta = (ClampMin = "0.0"))
	float HarmPerUnitStolen = 0.05f;

	// ---- Weakness and outages ----

	/** Wear and flood harm is multiplied by up to 1 + this from hidden weakening, smooth in the weakness. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0.0"))
	float WeaknessHarmBoost = 3.f;

	/** Weakness that gives about 63% of the boost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0.1"))
	float WeaknessScale = 5.f;

	/** How much of its effect a jammed work keeps while jammed, 0..1 (0 = stops entirely). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float JammedEffectShare = 0.f;

	// ---- Limits (not odds: spam and griefing guards) ----

	/** Shortest time between one player's attempts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "0.0", Units = "s"))
	float MinSecondsBetweenAttempts = 5.f;

	/** Most harm one work can take from sabotage per world day (0 = no limit). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "0.0"))
	float MaxHarmPerWorkPerWorldDay = 3.f;

	/** A saboteur must stand this close to the work (the site's ContributeRadius wins when larger). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Limits", meta = (ClampMin = "0.0", Units = "cm"))
	float ReachCm = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair")
	FDAPublicWorkSabotageRepairRules Repair;

	const FDAPublicWorkSabotageKindRules& ForKind(EDAPublicWorkSabotageKind Kind) const;
	FDAPublicWorkSabotageKindRules& ForKind(EDAPublicWorkSabotageKind Kind);
	const FDAPublicWorkSabotagePlaceRule& ForTier(EDAZoneRiskTier Tier) const;

	bool Validate(FString& OutError) const;
};

/** Everything one attempt is judged on. Built on the server from what it can see; never from anything a client sends but Care. */
struct DALIVELIHOODS_API FDAPublicWorkSabotageContext
{
	EDAPublicWorkSabotageKind Kind = EDAPublicWorkSabotageKind::Smash;

	// Saboteur
	/** Skill levels by ID (missing = level 1). */
	TMap<FName, int32> SkillLevels;
	/** Item IDs and counts in the saboteur's bags that this kind lists as tools. */
	TMap<FName, int32> ToolsHeld;
	/** 0 rushed .. 1 slow and careful. The one choice the player makes. */
	float Care = 0.5f;
	/** From GearNoise: 0 silent .. 1 loud. */
	float GearNoise = 0.f;
	EDAInfamyTier Infamy = EDAInfamyTier::Clean;
	/** Decayed count of sabotage this player was named for. */
	float Record = 0.f;

	// Scene
	/** 0 dark .. 1 bright, from SceneLight. */
	float Light = 1.f;
	EDAWeatherState Weather = EDAWeatherState::Clear;
	EDAWeatherState NextWeather = EDAWeatherState::Clear;
	float WeatherBlend = 0.f;
	/** Distance to the nearest villager's home. Large when there is none. */
	float DistanceToHomesCm = 100000.f;
	/** People near the work (not the saboteur): awake ones, resting ones, and watchers (guards) among the awake. */
	float Bystanders = 0.f;
	float Sleepers = 0.f;
	int32 Watchers = 0;
	/** Decayed alertness of the work's region. */
	float Alertness = 0.f;
	/** Extra watch points from the place (zone tier, faction land). */
	float PlaceWatchPoints = 0.f;

	// Work
	EDAPublicWorkKind WorkKind = EDAPublicWorkKind::Bridge;
	EDAPublicWorkMaterial Material = EDAPublicWorkMaterial::Auto;
	EDAPublicWorkCondition Condition = EDAPublicWorkCondition::Working;
	float Integrity = 100.f;
	/** Weakness already in it. */
	float Weakness = 0.f;
	/** Per-site hardness offset (a fortified bridge, a crumbling well). */
	float HardnessOffset = 0.f;
};

/** Both contests, factor by factor, for logs, tuning and tests. Saboteur-side factors are positive when they help. */
struct DALIVELIHOODS_API FDAPublicWorkSabotageOdds
{
	// Craft
	float CraftSkill = 0.f;
	float Tools = 0.f;
	float CareCraft = 0.f;
	float WorkConditions = 0.f;
	float Hardness = 0.f;
	float CraftMargin = 0.f;
	/** 0..1 how well it went, before spread. */
	float EffectStrength = 0.f;
	/** 0..1 mastery of the craft skills (weighted), for theft caps. */
	float CraftMastery = 0.f;
	/** The best tool's potency (poisons). 1 when the kind uses none. */
	float Potency = 1.f;
	/** The tool used up by this attempt, if any. */
	FName ConsumedTool;
	bool bHasTool = false;

	// Stealth
	float StealthSkill = 0.f;
	float Darkness = 0.f;
	float WeatherCover = 0.f;
	float Remoteness = 0.f;
	float CareQuiet = 0.f;
	float Gear = 0.f;

	float Watch = 0.f;
	float Eyes = 0.f;
	float Alert = 0.f;
	float Upkeep = 0.f;
	float NoiseHeard = 0.f;
	float Exposure = 0.f;
	float Clumsy = 0.f;
	float Suspicion = 0.f;

	float StealthTotal = 0.f;
	float WatchTotal = 0.f;
	/** StealthTotal - WatchTotal. */
	float StealthMargin = 0.f;
	float UnseenChance = 0.f;
	float IdentifiedChance = 0.f;
	/** 1 - Unseen - Identified. */
	float NoticedChance = 0.f;

	/** The craft level (out of SkillLevelScale) at which this try would land at half effect, for the skill system. */
	float Challenge = -1.f;
};

/** What one attempt did, before the world applies it. */
struct DALIVELIHOODS_API FDAPublicWorkSabotageOutcome
{
	EDAPublicWorkSabotageKind Kind = EDAPublicWorkSabotageKind::Smash;
	EDAPublicWorkSabotageDetection Detection = EDAPublicWorkSabotageDetection::Unseen;
	/** Effect after the spread, in the kind's units (see MaxEffect). */
	float Effect = 0.f;
	/** 0..1 share of the kind's MaxEffect. */
	float Strength = 0.f;
	FDAPublicWorkSabotageOdds Odds;
	/** How much the try teaches (0..1): a strong result most, but every try teaches. */
	float LearnWeight = 0.f;

	bool WasSeen() const { return Detection != EDAPublicWorkSabotageDetection::Unseen; }
};

/** How the law reads an attempt in its place, resolved before it starts. */
struct DALIVELIHOODS_API FDAPublicWorkSabotageLaw
{
	EDAPublicWorkSabotageAccess Access = EDAPublicWorkSabotageAccess::Crime;
	float InfamyScale = 1.f;
	float StandingScale = 1.f;
	float WatchPoints = 0.f;
	float IntegrityFloor = 0.f;
	/** The faction whose land it is (None = nobody's). */
	FName LandFaction;
	const FDAPublicWorkSabotageLandRule* Land = nullptr;
};

/** What was done to a work, for the law. The subsystem fills it after the world applied the outcome. */
struct DALIVELIHOODS_API FDAPublicWorkSabotageReport
{
	FDAPlayerKey Offender;
	FString OffenderName;
	FName WorkId;
	FName RegionId;
	FName TerritoryId;
	FVector Location = FVector::ZeroVector;
	EDAPublicWorkSabotageKind Kind = EDAPublicWorkSabotageKind::Smash;
	EDAPublicWorkSabotageCrime Crime = EDAPublicWorkSabotageCrime::Vandalism;
	EDAPublicWorkSabotageDetection Detection = EDAPublicWorkSabotageDetection::Unseen;
	EDAPublicWorkSabotageAccess Access = EDAPublicWorkSabotageAccess::Crime;
	/** Harm done (1 = a full-strength smash of a bridge). The justice system's crime magnitude. */
	float Harm = 0.f;
	/** Infamy this rule set suggests (0 when lawful or not identified). The justice hook decides what to give. */
	float SuggestedInfamy = 0.f;
	/** Standing changes applied, by faction. */
	TMap<FName, float> StandingDeltas;
	/** Items or coin (ItemId None) carried off. */
	FName StolenItem;
	int64 StolenCount = 0;
	double WorldHours = 0.0;

	bool IsCrime() const { return Access == EDAPublicWorkSabotageAccess::Crime; }
};

/** A value that halves every HalfLife hours: region alertness, a player's record, a work's urgency. */
struct DALIVELIHOODS_API FDAPublicWorkDecaying
{
	float Value = 0.f;
	double AtHours = 0.0;

	float ValueAt(double NowHours, float HalfLifeHours) const;
	void Add(double NowHours, float Amount, float HalfLifeHours);
};

/** Saved sabotage on one work. */
struct DALIVELIHOODS_API FDAPublicWorkSabotageState
{
	FName WorkId;
	/** Out of action until this world hour (jam). */
	double JamUntilHours = 0.0;
	/** Poisoned: world days left at Potency. 0 = clean. */
	float PoisonDays = 0.f;
	float PoisonPotency = 0.f;
	/** Hidden weakening. */
	float Weakness = 0.f;
	/** Harm done today (for MaxHarmPerWorkPerWorldDay) and which day. */
	float HarmToday = 0.f;
	int64 HarmDay = -1;
	FDAPublicWorkDecaying Urgency;
	/** Last world day villagers reacted. -1 = not yet. */
	int64 LastReactedDay = -1;
	int32 TimesSabotaged = 0;

	bool IsQuiet(double NowHours, float UrgencyHalfLife) const;
};

/** What a work's sabotage does to the works ledger right now. */
struct DALIVELIHOODS_API FDAPublicWorkOverlay
{
	/** Multiplies the work's effect strength (jam, poison). 1 = no change. */
	float EffectScale = 1.f;
	/** Multiplies wear and flood harm (weakness). 1 = no change. */
	float HarmScale = 1.f;
	/** Multiplies what villagers give toward its repair each day (urgency). 1 = no change. */
	float FundingScale = 1.f;
	/** For the site's visuals. */
	bool bJammed = false;
	bool bPoisoned = false;

	bool IsNeutral() const { return EffectScale == 1.f && HarmScale == 1.f && FundingScale == 1.f && !bJammed && !bPoisoned; }
	bool operator==(const FDAPublicWorkOverlay& Other) const
	{
		return EffectScale == Other.EffectScale && HarmScale == Other.HarmScale && FundingScale == Other.FundingScale && bJammed == Other.bJammed
			&& bPoisoned == Other.bPoisoned;
	}
	bool operator!=(const FDAPublicWorkOverlay& Other) const { return !(*this == Other); }
};

/** What villagers did about a sabotaged work in one day, for logs and later systems. */
struct DALIVELIHOODS_API FDAPublicWorkSabotageReaction
{
	FName WorkId;
	float JamHoursCleared = 0.f;
	float PoisonDaysCleansed = 0.f;
	/** Hidden weakening found today, and the integrity the villagers then took out. */
	float WeaknessFound = 0.f;
	float FoundDamage = 0.f;
};

/** What a day of reactions needs from the world. Everything optional. */
struct DALIVELIHOODS_API FDAPublicWorkSabotageDayContext
{
	/** Living villagers of a region. Unset = none. */
	TFunction<int32(FName /*Region*/)> VillagersIn;
	/** The work's condition now (to look closer at works under repair). Unset = Working. */
	TFunction<EDAPublicWorkCondition(FName /*WorkId*/)> ConditionOf;
	/** The region a work serves. Unset = None. */
	TFunction<FName(FName /*WorkId*/)> RegionOf;
};

/**
 * Pure sabotage rules and the saved sabotage state of one world: no actors, unit tested.
 * The works ledger (FDAPublicWorks) keeps integrity and repair rounds; this keeps what sabotage left behind and hands the
 * works ledger an overlay per work (OverlayFor).
 */
class DALIVELIHOODS_API FDAPublicWorksSabotage
{
public:
	// ---- Pure rules ----

	/** How the law reads sabotage of a work in its place. Siege and owner guild rules only apply when their flags are true. */
	static FDAPublicWorkSabotageLaw ResolveLaw(const FDAPublicWorkSabotageRules& Rules, EDAZoneRiskTier Tier, FName LandFaction, bool bOwnerGuildMember,
		bool bActiveSiegeFighter);

	/** The material a kind of work is usually made of. */
	static EDAPublicWorkMaterial DefaultMaterial(EDAPublicWorkKind Kind);
	static float MaterialHardness(EDAPublicWorkMaterial Material, EDAPublicWorkKind Kind, const FDAPublicWorkSabotageRules& Rules);

	/** 0..1 how well the scene is lit, from daylight, the moon (lit share 0..1, elevation in degrees) and village lamps. */
	static float SceneLight(float Daylight, float MoonIllumination, float MoonElevationDegrees, float DistanceToHomesCm, const FDAPublicWorkSabotageRules& Rules);

	/** 0..1 noise of worn armour. */
	static float GearNoise(TConstArrayView<EDAArmourClass> Worn, const FDAPublicWorkSabotageRules& Rules);

	/** Both contests for one attempt. */
	static FDAPublicWorkSabotageOdds Judge(const FDAPublicWorkSabotageContext& Context, const FDAPublicWorkSabotageRules& Rules);

	/** Resolves an attempt with two rolls in [0,1): one spreads the effect, one decides who saw. */
	static FDAPublicWorkSabotageOutcome Resolve(const FDAPublicWorkSabotageContext& Context, const FDAPublicWorkSabotageRules& Rules, double EffectRoll,
		double DetectRoll);

	/** Real seconds an attempt takes. */
	static float AttemptSeconds(EDAPublicWorkSabotageKind Kind, float Care, const FDAPublicWorkSabotageRules& Rules);

	/** Harm of an applied effect (Smash: integrity actually lost; Steal: units and coin taken; others: the effect). */
	static float HarmOf(EDAPublicWorkSabotageKind Kind, float AppliedEffect, int64 UnitsStolen, int64 CoinsStolen, const FDAPublicWorkSabotageRules& Rules);

	/** Infamy a crime suggests: smooth in harm (soft-capped near 3 full attempts), only when identified and a crime. */
	static float SuggestedInfamy(EDAPublicWorkSabotageKind Kind, float Harm, EDAPublicWorkSabotageDetection Detection, const FDAPublicWorkSabotageLaw& Law,
		const FDAPublicWorkSabotageRules& Rules);

	/** Standing changes for the harm, by faction, by who saw. */
	static void StandingDeltas(EDAPublicWorkSabotageKind Kind, EDAPublicWorkKind WorkKind, float Harm, EDAPublicWorkSabotageDetection Detection,
		const FDAPublicWorkSabotageLaw& Law, const FDAPublicWorkSabotageRules& Rules, TMap<FName, float>& OutDeltas);

	/** Most units / coins one theft can take at this mastery and strength. */
	static int32 StealUnitCap(float CraftMastery, float Strength, const FDAPublicWorkSabotageRules& Rules);
	static int64 StealCoinCap(float CraftMastery, float Strength, const FDAPublicWorkSabotageRules& Rules);

	// ---- State ----

	const FDAPublicWorkSabotageState* FindState(FName WorkId) const { return States.Find(WorkId); }
	float GetAlertness(FName Region, double NowHours, const FDAPublicWorkSabotageRules& Rules) const;
	float GetRecord(const FString& PlayerKey, double NowHours, const FDAPublicWorkSabotageRules& Rules) const;

	/** Harm the work can still take today under MaxHarmPerWorkPerWorldDay (a large number when there is no limit). */
	float HarmRoomToday(FName WorkId, double NowHours, const FDAPublicWorkSabotageRules& Rules) const;

	/**
	 * Records an applied attempt. AppliedEffect is what really happened (a smash stopped by the floor, a theft limited by
	 * bags). Jam, poison and weakness go on the work's state here; integrity loss and theft are applied by the caller to
	 * the works ledger first. Alertness and urgency rise when anyone knows (seen, or the result is plain to see).
	 */
	void Record(FName WorkId, FName Region, const FString& PlayerKey, const FDAPublicWorkSabotageOutcome& Outcome, float AppliedEffect, float Potency,
		float Harm, double NowHours, const FDAPublicWorkSabotageRules& Rules);

	/** What the work's sabotage does to the works ledger now. */
	FDAPublicWorkOverlay OverlayFor(FName WorkId, double NowHours, const FDAPublicWorkSabotageRules& Rules) const;

	/**
	 * Villagers react, once per world day per work: clear jams, cleanse poison, look for hidden weakening. Returns the
	 * reactions; FoundDamage on a reaction is for the caller to apply to the works ledger. Also returns, in OutSafety,
	 * the Safety each region's villagers lose today from poisoned wells.
	 */
	TArray<FDAPublicWorkSabotageReaction> StepDays(const FDAPublicWorkSabotageDayContext& Context, double NowHours, const FDAPublicWorkSabotageRules& Rules,
		TMap<FName, float>& OutSafety);

	/** Every work with saved sabotage, sorted by ID (deterministic saves). */
	TArray<FDAPublicWorkSabotageState> GetSortedStates() const;

	/** Region alertness and player records, sorted by key. */
	TArray<TPair<FName, FDAPublicWorkDecaying>> GetSortedAlertness() const;
	TArray<TPair<FString, FDAPublicWorkDecaying>> GetSortedRecords() const;

	void Restore(TArray<FDAPublicWorkSabotageState>&& SavedStates, TArray<TPair<FName, FDAPublicWorkDecaying>>&& SavedAlertness,
		TArray<TPair<FString, FDAPublicWorkDecaying>>&& SavedRecords);

	/** Drops states that have nothing left in them (no jam, poison, weakness or urgency), and faded records. */
	void Prune(double NowHours, const FDAPublicWorkSabotageRules& Rules);

private:
	TMap<FName, FDAPublicWorkSabotageState> States;
	TMap<FName, FDAPublicWorkDecaying> Alertness;
	TMap<FString, FDAPublicWorkDecaying> Records;
};
