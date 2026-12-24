// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAWeaponTypes.h"
#include "DAForensicsReading.generated.h"

/**
 * How well a death site can be read, from many things at once: the reader's Tracking skill against the site's age,
 * the rain and snow since, the ground, how many people have walked over it, the light, how heavy and how careful the
 * killer was, and the Rootrot. Everything is a designer setting (Project Settings > Game > DarkAge Forensics).
 *
 *   Clarity = BaseClarity + SkillWeight * skill + FreshBonus
 *           - AgeWeight * age/AgeHorizon - Washout - Traffic - Darkness - Stealth - Rootrot
 *           + Softness + Heft                                  (each term has its own weight and cap)
 *
 * Each piece of detail (time, wound, weapon, attackers, direction, distance, trail signs) appears once Clarity
 * reaches that detail's threshold. Pure and deterministic, so it is testable without a world.
 */

/** The weather at a site, as the death-site records see it (DASimulation maps its own weather onto this). */
UENUM(BlueprintType)
enum class EDAForensicWeather : uint8
{
	Dry,
	Fog,
	Rain,
	Storm,
	Snow,
};

/** Every tracking number a designer can change. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDATrackingTuning
{
	GENERATED_BODY()

	/** Fills the default ground table (snow, mud, sand, dirt, grass, wood, gravel, stone, rock). */
	FDATrackingTuning();

	// ---- Skill and base ----

	/** Clarity before anything else counts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Skill", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float BaseClarity = 0.3f;

	/** Clarity a level-100 tracker adds (scales linearly from level 0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Skill", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float SkillWeight = 0.7f;

	// ---- Age ----

	/** World hours over which age takes AgeWeight off. Older sites keep losing clarity past this, capped at AgeCap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Age", meta = (ClampMin = "0.1", Units = "Hours"))
	float AgeHorizonHours = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Age", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float AgeWeight = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Age", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float AgeCap = 0.6f;

	/** Sites younger than this (world hours) are easier to read and teach more. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Age", meta = (ClampMin = "0.0", Units = "Hours"))
	float FreshHours = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Age", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FreshBonus = 0.1f;

	/** Most the age reading can be off, at clarity 0 (none at clarity 1). 0.3 = 30%. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Age", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxAgeFuzz = 0.3f;

	// ---- Weather (washout is counted in "rain hours": a world hour of steady rain is 1) ----

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Weather", meta = (ClampMin = "0.0"))
	float FogWashPerHour = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Weather", meta = (ClampMin = "0.0"))
	float RainWashPerHour = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Weather", meta = (ClampMin = "0.0"))
	float StormWashPerHour = 2.5f;

	/** Falling snow covers prints. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Weather", meta = (ClampMin = "0.0"))
	float SnowWashPerHour = 1.5f;

	/** Clarity lost per rain hour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Weather", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WashoutWeight = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Weather", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float WashoutCap = 0.6f;

	// ---- Traffic ----

	/** Clarity lost for each different person who walked over the site since. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Traffic", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TrafficWeightPerPasser = 0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Traffic", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float TrafficCap = 0.4f;

	/** How close someone must pass to trample the site, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Traffic", meta = (ClampMin = "50.0", Units = "cm"))
	float TrafficRadius = 500.f;

	/** Count NPCs and creatures passing, not only players (costs more server time). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Traffic")
	bool bCountAllPawns = false;

	// ---- Light ----

	/** Clarity lost in full darkness (scaled by how dark it is). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Light", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DarknessWeight = 0.2f;

	/** Least light a reader ever has (moonlight, a lantern). 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Light", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LightFloor = 0.25f;

	// ---- Ground ----

	/** Clarity added on the softest ground and taken on the hardest (0.5 softness is neutral). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Ground", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SoftnessWeight = 0.25f;

	/** Softness by physical material name. A key matches when the material's name contains it (case ignored). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Ground")
	TMap<FName, float> SurfaceSoftness;

	/** Softness where no material matches. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Ground", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DefaultSoftness = 0.5f;

	// ---- The killer ----

	/** Clarity added for the heaviest killer and taken for the lightest (0.5 heft is neutral). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Killer", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeftWeight = 0.15f;

	/** Heft (0..1) by the heaviest armour the killer wore. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Killer", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeftUnarmoured = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Killer", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeftCloth = 0.3f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Killer", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeftLeather = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Killer", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeftMail = 0.7f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Killer", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeftPlate = 0.9f;
	/** Creatures and anything else. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Killer", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeftCreature = 0.6f;

	/** Clarity a fully stealthy killer takes off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Killer", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StealthWeight = 0.3f;

	/** Skill whose level (/100) is the killer's stealth. None = no one is stealthy yet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Killer")
	FName StealthSkillId;

	/** Clarity the Rootrot takes off: it twists the ground and the body. The grey veins always show. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Killer", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RootrotWeight = 0.1f;

	// ---- What each clarity reveals (thresholds 0..1; above 1 = never) ----

	/** "About 40 minutes ago" instead of "within the hour". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Reveals", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float ExactTimeAt = 0.5f;

	/** "An edged blade" instead of "deep cuts". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Reveals", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float WeaponClassAt = 0.4f;

	/** "An axe": the weapon family. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Reveals", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float WeaponKindAt = 0.75f;

	/** "One attacker" or "more than one". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Reveals", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float AttackersRoughAt = 0.45f;

	/** The exact number of attackers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Reveals", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float AttackersExactAt = 0.7f;

	/** Below this the tracks read as gone cold. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Reveals", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float DirectionAt = 0.3f;

	/** Eight compass points instead of four. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Reveals", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float FineDirectionAt = 0.55f;

	/** How far the trail runs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Reveals", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float DistanceAt = 0.6f;

	/** Trail signs the reader alone can see and follow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Reveals", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float TrailSignsAt = 0.8f;

	// ---- Trail ----

	/** How many points of the killer's path are kept (and how many signs can show). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Trail", meta = (ClampMin = "1", ClampMax = "16"))
	int32 TrailPoints = 5;

	/** Real seconds between points. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Trail", meta = (ClampMin = "1.0", Units = "s"))
	float TrailPointIntervalSeconds = 8.f;

	/** Real seconds a trail sign stays up for its reader. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Trail", meta = (ClampMin = "5.0", Units = "s"))
	float TrailSignLifetimeSeconds = 120.f;

	// ---- Training ----

	/** Weight of a first look at a site (repeat looks at the same site teach nothing). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Training", meta = (ClampMin = "0.0"))
	float InspectWeight = 1.f;

	/** Extra weight for a fresh site. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Training", meta = (ClampMin = "0.0"))
	float FreshWeightBonus = 0.5f;

	/** Challenge (1..100, the skill's scale) a site of full difficulty counts as. Harder sites teach more. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tracking|Training", meta = (ClampMin = "1.0", ClampMax = "100.0"))
	float ChallengeAtFullDifficulty = 90.f;

	/** Heft for an armour class. */
	float HeftFor(EDAArmourClass Armour) const;

	/** Softness for a physical material name (a key contained in it, case ignored). */
	float SoftnessFor(const FString& MaterialName) const;

	/** Rain hours added per world hour of Weather. */
	float WashPerHour(EDAForensicWeather Weather) const;
};

/** Everything that decides one reading. */
struct DAGAMEPLAY_API FDAForensicReadInput
{
	/** The reader's Tracking level, 0..100 (0 = untrained). */
	int32 SkillLevel = 0;
	/** World seconds since the death. */
	double ElapsedSeconds = 0.0;
	/** Rain hours over the site since (see FDATrackingTuning). */
	float Washout = 0.f;
	/** Different people who walked over the site since. */
	int32 Traffic = 0;
	/** Light now, 0..1 (1 = full daylight). */
	float Light = 1.f;
	/** Ground softness 0..1. */
	float Softness = 0.5f;
	/** How heavy the killer was 0..1. */
	float Heft = 0.5f;
	/** How careful the killer was 0..1. */
	float Stealth = 0.f;
	bool bRootrot = false;
};

/** What one reading can make out. */
struct DAGAMEPLAY_API FDAForensicReading
{
	float Clarity = 0.5f;
	/** How hard the site was, 0..1 (all the penalties, before skill). Drives training. */
	float Difficulty = 0.f;

	bool bExactTime = false;
	/** Most the age reads off by (0.3 = 30%). */
	float AgeFuzz = 0.f;
	/** 0 rough ("deep cuts"), 1 class ("an edged blade"), 2 family ("an axe"). */
	int32 WoundDetail = 0;
	/** 0 nothing, 1 one or more than one, 2 the exact number. */
	int32 AttackerDetail = 0;
	/** 0 gone cold, 4 or 8 compass points. */
	int32 DirectionPoints = 0;
	bool bDistance = false;
	bool bTrailSigns = false;
	/**
	 * Legacy readings only: tracks go cold after Rules.TrackLifetime x this. Negative (the default) = clarity alone
	 * decides, which already counts age.
	 */
	double TrackLifetimeScale = -1.0;

	/** The single-precision reading PR 70 shipped with (no factors): same text as before for the same precision. */
	static FDAForensicReading FromPrecision(float Precision);

	/** The factor-based reading. */
	static FDAForensicReading Compute(const FDATrackingTuning& Tuning, const FDAForensicReadInput& Input);
};
