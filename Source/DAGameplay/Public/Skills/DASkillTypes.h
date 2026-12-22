// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DASkillTypes.generated.h"

/**
 * Classless, use-based skills as plain data.
 *
 * There are no classes and no level for the character as a whole. A player (or an NPC) gets better at what they
 * actually do: swinging a sword trains Swords, felling trees trains Woodcutting, forging trains Smithing. Gear still
 * decides the role (a bow makes you an archer); skills only scale how well you do it.
 *
 * Everything in this header is plain data, readable by the server simulation and by tests without an actor.
 */

/** Used to group skills on screen. Has no effect on the rules. */
UENUM(BlueprintType)
enum class EDASkillCategory : uint8
{
	Combat,
	Gathering,
	Crafting,
	Other,
};

/**
 * What a skill does when the owner keeps using it. Classless characters can't be good at everything: the total
 * skill points are capped, and a player picks which skills may give way when they learn something new.
 */
UENUM(BlueprintType)
enum class EDASkillLock : uint8
{
	/** Gains from use. The default. */
	Raise,
	/** Neither gains nor loses. */
	Lock,
	/** Never gains, and gives up levels when a raised skill needs room under the total cap. */
	Lower,
};

/** What a skill's level changes. Each value is a fraction at the skill's top level: 0.5 = +50%, -0.25 = -25%. */
UENUM(BlueprintType)
enum class EDASkillEffect : uint8
{
	/** Weapon damage of every hit made with the activity's weapon. */
	Damage,
	/** Stamina cost of the activity's swing (negative = cheaper). */
	StaminaCost,
	/** Extra items from a gathering node, on average (1.0 = double). Never fewer than the roll gave. */
	GatherYield,
	/** Craft time (negative = faster). */
	CraftTime,
};

/**
 * One kind of use that trains a skill. Activity keys are dotted names the server reports, for example
 * "Weapon.Sword", "Gather.IronVein" or "Recipe.Recipe_Sword". A key here matches a reported activity that is
 * equal to it or starts with it followed by a dot, so "Weapon" would match every weapon.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASkillActivity
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	FName ActivityKey;

	/** Experience for one use at a fair challenge, before the anti-farming rules. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (ClampMin = "0.0"))
	float XpPerUse = 100.f;

	/**
	 * How hard this use is, on the same 1..MaxLevel scale as the skill. Below 0 = the server works it out for each
	 * use (the target's toughness for weapons, the craft time for recipes). Uses far below the skill's level give
	 * nothing, so a master can't train on hares.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float Challenge = -1.f;
};

/** One effect of a skill, growing linearly from nothing at level 1 to AtMaxLevel at the top level. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASkillEffectSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	EDASkillEffect Effect = EDASkillEffect::Damage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float AtMaxLevel = 0.f;
};

/** Everything about one skill. Lives on a UDASkillDefinition asset; code presets fill the gaps. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASkillSpec
{
	GENERATED_BODY()

	/** Set from the asset name; the key in saves and on the wire. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skill")
	FName SkillId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	EDASkillCategory Category = EDASkillCategory::Other;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (ClampMin = "2", ClampMax = "1000"))
	int32 MaxLevel = 100;

	/** Multiplies the shared experience curve: 2 = this skill needs twice the experience per level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (ClampMin = "0.01"))
	float XpCurveScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	TArray<FDASkillActivity> Activities;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	TArray<FDASkillEffectSpec> Effects;
};

/** One skill's progress. Level is derived from Xp and kept for replication and display. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASkillProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	FName SkillId;

	/** Total experience in this skill. Whole points, so saves and replays never drift. */
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	int64 Xp = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	EDASkillLock Lock = EDASkillLock::Raise;

	bool operator==(const FDASkillProgress& Other) const
	{
		return SkillId == Other.SkillId && Xp == Other.Xp && Level == Other.Level && Lock == Other.Lock;
	}
};

/**
 * Someone's skills: a player's, kept by UDASkillComponent, or an NPC's, kept as plain data by whoever owns the
 * NPC. Skills never used are simply absent and read as level 1.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASkillSet
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	TArray<FDASkillProgress> Skills;

	const FDASkillProgress* Find(FName SkillId) const
	{
		return Skills.FindByPredicate([SkillId](const FDASkillProgress& P) { return P.SkillId == SkillId; });
	}
	FDASkillProgress* Find(FName SkillId)
	{
		return Skills.FindByPredicate([SkillId](const FDASkillProgress& P) { return P.SkillId == SkillId; });
	}
	int32 IndexOf(FName SkillId) const
	{
		return Skills.IndexOfByPredicate([SkillId](const FDASkillProgress& P) { return P.SkillId == SkillId; });
	}
	int32 GetLevel(FName SkillId) const
	{
		const FDASkillProgress* Found = Find(SkillId);
		return Found ? Found->Level : 1;
	}
};

/**
 * The shared tuning: the experience curve, the total cap and the anti-farming rules.
 * Project Settings > Game > DarkAge Skills. Every number is a proposal, not settled.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDASkillRules
{
	GENERATED_BODY()

	/** Total skill points (levels above 1, summed over every skill) a character can hold. 0 = no cap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cap", meta = (ClampMin = "0"))
	int32 TotalPointCap = 600;

	/** Experience to reach level L is CurveBaseXp x (L - 1) ^ CurveExponent, times the skill's XpCurveScale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve", meta = (ClampMin = "1"))
	int64 CurveBaseXp = 250;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve", meta = (ClampMin = "1.0", ClampMax = "4.0"))
	float CurveExponent = 2.f;

	/** A use this many levels below the skill gives nothing; in between it fades linearly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge", meta = (ClampMin = "1.0"))
	float TrivialGap = 25.f;

	/** Extra experience per level a use is above the skill... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge", meta = (ClampMin = "0.0"))
	float BonusPerLevelAbove = 0.02f;

	/** ...up to this much extra. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge", meta = (ClampMin = "0.0"))
	float MaxChallengeBonus = 0.5f;

	/** Challenge of a weapon hit = the target's max health x this (a wolf's 45 health is about 11). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge", meta = (ClampMin = "0.0"))
	float ChallengePerTargetHealth = 0.25f;

	/**
	 * A player target is rated by their best combat skill level plus their gear score x PlayerChallengePerGearPoint,
	 * instead of their health (100 health is only challenge 25, so past about level 50 fighting players taught
	 * nothing). Two veterans keep teaching each other; a veteran hitting a newcomer learns nothing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge")
	bool bRatePlayerTargetsBySkill = true;

	/** Challenge levels each point of a player target's gear score adds (ten level 1 items = 5 levels). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge", meta = (ClampMin = "0.0", EditCondition = "bRatePlayerTargetsBySkill"))
	float PlayerChallengePerGearPoint = 0.5f;

	/** Challenge of a craft = its craft seconds x this (a 20 second sword is 40). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge", meta = (ClampMin = "0.0"))
	float ChallengePerCraftSecond = 2.f;

	/** A craft counts as one use per this many craft seconds (at least one), so long crafts teach more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Challenge", meta = (ClampMin = "0.1", Units = "s"))
	float CraftSecondsPerUse = 5.f;

	/** Uses on the same source (one target, one node) inside the window that still give full experience... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repeats", meta = (ClampMin = "0"))
	int32 RepeatFreeUses = 15;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repeats", meta = (ClampMin = "1.0", Units = "s"))
	float RepeatWindowSeconds = 300.f;

	/** ...after which each further use gives this fraction of the one before... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repeats", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RepeatDecay = 0.75f;

	/** ...but never less than this fraction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repeats", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RepeatFloor = 0.05f;

	/** Experience recently earned in one skill fades with this half-life... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fatigue", meta = (ClampMin = "1.0", Units = "s"))
	float FatigueHalfLifeSeconds = 3600.f;

	/** ...and once it is above this, further gains in that skill are multiplied by FatigueMultiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fatigue", meta = (ClampMin = "0"))
	int64 FatigueSoftXp = 25000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fatigue", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FatigueMultiplier = 0.25f;

	/** Gains in one skill closer together than this are ignored (guards against anything reporting too often). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repeats", meta = (ClampMin = "0.0", Units = "s"))
	float MinSecondsBetweenGains = 0.2f;
};

/** Why a matching skill did not gain from a use. */
enum class EDASkillGainOutcome : uint8
{
	Gained,
	/** The skill is set to Lock or Lower. */
	NotRaising,
	/** Already at the skill's top level. */
	AtMaxLevel,
	/** The total cap is full and no skill is set to Lower; experience stops just short of the next level. */
	CapFull,
	/** The use was too easy, too repetitive or too soon after the last; nothing gained. */
	NothingEarned,
};

/** What one use did to one skill. */
struct DAGAMEPLAY_API FDASkillGain
{
	FName SkillId;
	EDASkillGainOutcome Outcome = EDASkillGainOutcome::NothingEarned;
	int64 XpGained = 0;
	int32 OldLevel = 1;
	int32 NewLevel = 1;
	/** Skills set to Lower that gave up levels to make room, one entry per level given up. */
	TArray<FName> LoweredSkills;
	/** The total cap stopped this gain short of a level. */
	bool bStoppedByCap = false;
};

/** One use, as the server reports it. */
struct DAGAMEPLAY_API FDASkillUse
{
	/** Every activity this use counts as (for a craft: the recipe and its tags). A skill gains once at most. */
	TArray<FName> Activities;
	/** The use's challenge when the skill's activity does not fix one. Below 0 = a fair challenge. */
	float Challenge = -1.f;
	/** How many uses this counts as (a long craft counts as several). */
	float Weight = 1.f;
	/** What was used (a target, a node), for the repeat rule. None = no repeat rule. */
	FName SourceKey;
	/** Server time in seconds, for the repeat, fatigue and spacing rules. */
	double NowSeconds = 0.0;
};

/**
 * Short-lived anti-farming memory for one character: recent sources, recent experience and the last gain per
 * skill. Never saved and never replicated; a restart simply forgets it. NPCs can go without one.
 */
struct DAGAMEPLAY_API FDASkillGainTracker
{
	struct FSource
	{
		FName Key;
		int32 Uses = 0;
		double WindowStart = 0.0;
	};

	struct FSkillMemory
	{
		FName SkillId;
		double LastGainSeconds = -1.0e18;
		double RecentXp = 0.0;
		double RecentAt = 0.0;
		TArray<FSource> Sources;
	};

	/** Most sources remembered per skill; the oldest window is forgotten first. */
	static constexpr int32 MaxSourcesPerSkill = 32;

	TArray<FSkillMemory> Skills;

	FSkillMemory& FindOrAdd(FName SkillId);
	const FSkillMemory* Find(FName SkillId) const;
};
