// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Forensics/DAForensicsReading.h"
#include "Items/DAWeaponTypes.h"
#include "DAForensicsTypes.generated.h"

/**
 * Forensics: what a death site tells someone who looks closely. Plain data and pure functions, no world or actor,
 * so every rule here is testable on its own. UDADeathSiteSubsystem records the facts on the server and
 * FDAForensics::Describe turns them into the fuzzed text a player reads. The text never names the killer.
 *
 * Times are world seconds (the in-world clock, 4 world seconds to 1 real second by default), so "about 40 minutes
 * ago" means 40 minutes of the world's day.
 */

/** What kind of place it is. Picks the marker's prompt and the opening sentence. */
UENUM(BlueprintType)
enum class EDADeathSiteKind : uint8
{
	/** Where a player fell: their remains while those last, then bloodied ground. */
	PlayerRemains,
	/** Where an NPC died for good. */
	NpcGrave,
};

/** How they died, as far as the body shows. */
enum class EDAForensicCause : uint8
{
	/** Nothing readable: a fall, a hazard, an admin command. */
	Unknown,
	Violence,
	Starvation,
	OldAge,
};

/** The wounds, for violent deaths. */
enum class EDAForensicWound : uint8
{
	None,
	/** Edged weapons: daggers, swords, axes. */
	Blade,
	/** A point used up close: a spear. */
	Point,
	/** Arrows, from a distance. */
	Arrows,
	Blunt,
	/** Hollow Art or another working: no wound to speak of. */
	Arcane,
	/** A wild animal's teeth and claws. */
	Beast,
	/** Something that is neither man nor beast (the root-touched, the restless dead). */
	Monster,
	/** People with weapons, kind unknown (bandits, soldiers, another NPC). */
	Weapons,
};

/** Who left the tracks leading away. */
enum class EDAForensicTrackMaker : uint8
{
	None,
	Person,
	Beast,
	Unknown,
};

/**
 * Everything the server keeps about one death site. Server only: clients only ever see the finished text.
 * The killer's identity is deliberately not stored here, so nothing built on this can leak it.
 */
struct DAGAMEPLAY_API FDADeathRecord
{
	/** Assigned by the ledger; 0 until added. */
	int64 Id = 0;
	EDADeathSiteKind Kind = EDADeathSiteKind::PlayerRemains;
	FVector Location = FVector::ZeroVector;
	/** World seconds. */
	double DeathWorldTime = 0.0;
	/** World seconds; the record and its marker go after this. */
	double ExpiresWorldTime = 0.0;

	EDAForensicCause Cause = EDAForensicCause::Unknown;
	EDAForensicWound Wound = EDAForensicWound::None;
	/** The weapon family, when the killer's weapon was known. */
	EDAWeaponKind WeaponKind = EDAWeaponKind::Unarmed;
	bool bWeaponKindKnown = false;
	bool bRootrotTouched = false;

	/** True when something killed them, even if it left no trail we could read. */
	bool bHadKiller = false;
	EDAForensicTrackMaker TrackMaker = EDAForensicTrackMaker::None;
	/** True once the killer was seen moving away; HeadingDegrees is then valid. */
	bool bHasHeading = false;
	/** Compass bearing from the site to where the killer went: 0 north (+X), 90 east (+Y). */
	float HeadingDegrees = 0.f;

	/** NPC graves: who lies here ("Edda Wainwright, Barrow tanner"). Players are never named. */
	FString VictimLabel;
	/** Player remains: the loot container is gone (emptied, crumbled, or lost to a restart). */
	bool bRemainsGone = false;

	// ---- Tracking factors (see FDATrackingTuning) ----

	/** Different attackers who hurt the victim just before the end. 0 = unknown. */
	int32 AttackerCount = 0;
	/** Ground softness at the site 0..1. */
	float Softness = 0.5f;
	/** How heavy the killer was 0..1. */
	float Heft = 0.5f;
	/** How careful the killer was 0..1. */
	float Stealth = 0.f;
	/** Rain hours over the site since the death. */
	float Washout = 0.f;
	/** Different people who walked over the site since. */
	int32 Traffic = 0;
	/** Where the killer went, oldest first (a few points, a few seconds apart). */
	TArray<FVector> TrailPoints;
	/** How far from the site the trail was last seen, in cm. */
	float TrackDistance = 0.f;
	/** World seconds of the last weather and traffic look. Server bookkeeping, not saved. */
	double LastExposureWorldTime = 0.0;

	bool IsExpired(double WorldNow) const { return WorldNow >= ExpiresWorldTime; }
};

/** Tuning for recording and reading death sites. Built from UDADeathSiteSubsystem's config. */
struct DAGAMEPLAY_API FDAForensicRules
{
	/** How long a player's death site can be read, in world seconds (6 world hours = 1.5 real hours). */
	double PlayerSiteLifetime = 6.0 * 3600.0;
	/** How long an NPC's grave stays, in world seconds (14 world days = 3.5 real days). */
	double NpcGraveLifetime = 14.0 * 86400.0;
	/** How long a killer's tracks stay readable at precision 0.5, in world seconds. Scales with precision. */
	double TrackLifetime = 3.0 * 3600.0;
	/** Furthest a player may be from the site they inspect, in cm. */
	float InspectRadius = 400.f;
	/** How far the killer must have gone before the tracks show a direction, in cm. */
	float MinTrackDistance = 600.f;
	/** Most records kept; past this the oldest go first. */
	int32 MaxRecords = 2048;
	/** Precision with no skill (0..1). */
	float BasePrecision = 0.5f;
};

/** All the death sites on a server. Plain data: the subsystem owns one, the save system copies it. */
class DAGAMEPLAY_API FDADeathSiteLedger
{
public:
	/**
	 * Adds Record (its Id is assigned) and returns the new id. When that takes the ledger past MaxRecords, the oldest
	 * records go first and their ids are added to OutEvicted.
	 */
	int64 Add(FDADeathRecord Record, int32 MaxRecords, TArray<int64>* OutEvicted = nullptr);

	FDADeathRecord* Find(int64 RecordId);
	const FDADeathRecord* Find(int64 RecordId) const;

	/** The unexpired record nearest Location within MaxDistance (the newest wins a tie), or null. */
	const FDADeathRecord* FindNearest(const FVector& Location, float MaxDistance, double WorldNow) const;

	/** Removes expired records. Their ids go into OutRemoved. Returns how many went. */
	int32 Prune(double WorldNow, TArray<int64>* OutRemoved = nullptr);

	/** Replaces everything (save loading). NextId never goes backwards, so new ids never repeat a loaded one. */
	void Restore(TArray<FDADeathRecord> InRecords, int64 InNextId);

	const TArray<FDADeathRecord>& GetRecords() const { return Records; }
	int64 GetNextId() const { return NextId; }
	int32 Num() const { return Records.Num(); }

private:
	TArray<FDADeathRecord> Records;
	int64 NextId = 1;
};

/** Turning records into words. Pure and deterministic: the same inputs always give the same text. */
struct DAGAMEPLAY_API FDAForensics
{
	/** Precision 0..1 from a skill level (1..100): rises evenly from BasePrecision to 1, so training never hurts. */
	static float PrecisionFromSkill(int32 SkillLevel, float BasePrecision);

	/** The wound a weapon leaves. */
	static EDAForensicWound WoundFromWeapon(const FDAWeaponStats& Weapon);

	/** Compass bearing (0 north = +X, 90 east = +Y) from From to To, ignoring height. */
	static float BearingDegrees(const FVector& From, const FVector& To);

	/** "north", "northeast"... Eight points when bEightWay, else the four cardinal points. */
	static FText CompassPoint(float Bearing, bool bEightWay);

	/** "about 40 minutes ago", "a few hours ago"... ElapsedSeconds is world seconds. FuzzRoll in [0,1) adds the fuzz. */
	static FText AgePhrase(double ElapsedSeconds, float Precision, float FuzzRoll);

	/** The same, from a reading's own detail: exact or rough, and how far off it may be (0.3 = 30%). */
	static FText AgePhraseFor(double ElapsedSeconds, bool bExact, float MaxFuzz, float FuzzRoll);

	/** "arrows", "an edged blade", "a sword"... Finer with precision. Empty for no wound. */
	static FText WoundPhrase(const FDADeathRecord& Record, float Precision);

	/** The same at a reading's wound detail: 0 rough, 1 class, 2 family. */
	static FText WoundPhraseAt(const FDADeathRecord& Record, int32 Detail);

	/** "one attacker", "more than one attacker", "three attackers". Empty when unknown or not read. */
	static FText AttackerPhrase(int32 AttackerCount, int32 Detail);

	/** Paces (75 cm) for a distance in cm, rounded to a readable number. */
	static int32 PacesFor(float DistanceCm);

	/** How long tracks stay readable for this precision, in world seconds. */
	static double TrackLifetimeFor(const FDAForensicRules& Rules, float Precision);

	/**
	 * The whole description: what the place is, how long ago and by what, Rootrot, and which way the tracks lead.
	 * Seed fixes the fuzz, so asking again gives the same answer (pass something stable per inspector and record).
	 */
	static FText Describe(const FDADeathRecord& Record, double WorldNow, float Precision, uint64 Seed, const FDAForensicRules& Rules);

	/** The description for a full reading (FDAForensicReading::Compute). Describe is this with FromPrecision. */
	static FText DescribeReading(const FDADeathRecord& Record, double WorldNow, const FDAForensicReading& Reading, uint64 Seed,
		const FDAForensicRules& Rules);

	/** Stable seed for one inspector looking at one record. */
	static uint64 MakeSeed(int64 RecordId, int64 InspectorKey);

	/** A number in [0,1) from Seed and a salt. */
	static float Roll(uint64 Seed, uint32 Salt);
};
