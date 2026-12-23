// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Skills/DASkillTypes.h"

/**
 * The known skills, by ID, as plain specs. UDASkillCatalogSubsystem fills one from assets and code presets; tests
 * and the NPC simulation can build their own.
 */
class DAGAMEPLAY_API FDASkillCatalog
{
public:
	/** Adds or replaces a spec. Returns false (and adds nothing) if the spec is invalid. */
	bool Add(const FDASkillSpec& Spec);

	const FDASkillSpec* Find(FName SkillId) const;
	bool Contains(FName SkillId) const { return Find(SkillId) != nullptr; }
	const TArray<FDASkillSpec>& GetAll() const { return Specs; }
	int32 Num() const { return Specs.Num(); }

	/** A skill trained by a use, with the activity entry that matched (the longest matching key). */
	struct FMatch
	{
		const FDASkillSpec* Spec = nullptr;
		const FDASkillActivity* Activity = nullptr;
	};

	/**
	 * Every skill trained by any of Activities, each at most once, in SkillId order (so results never depend on
	 * load order). For each skill the longest matching activity key wins.
	 */
	TArray<FMatch> FindMatches(TConstArrayView<FName> Activities) const;

private:
	TArray<FDASkillSpec> Specs;
};

/** Skill rules as pure functions over plain data. Server code and tests call these; nothing here needs a world. */
struct DAGAMEPLAY_API FDASkillLogic
{
	/** Technical limit on any level, so arithmetic stays safe. Far beyond what play can reach; not a design cap. */
	static constexpr int32 LevelLimit = 10000;

	/** Empty if the spec is usable, otherwise the first problem. */
	static FString Validate(const FDASkillSpec& Spec);

	/** True if ActivityKey (from a skill) matches Activity (as reported): equal, or a prefix followed by a dot. */
	static bool KeyMatches(FName ActivityKey, FName Activity);

	/** "Weapon" + "Sword" -> "Weapon.Sword". */
	static FName MakeActivity(const TCHAR* Prefix, const FString& Name);

	// ---- Curve ----

	/** Total experience needed to reach Level (0 for level 1). Levels are clamped to 1..LevelLimit. */
	static int64 XpForLevel(const FDASkillSpec& Spec, const FDASkillRules& Rules, int32 Level);

	/** The level Xp has reached. */
	static int32 LevelForXp(const FDASkillSpec& Spec, const FDASkillRules& Rules, int64 Xp);

	/** 0..1 through the current level; 1 at LevelLimit. */
	static float ProgressInLevel(const FDASkillSpec& Spec, const FDASkillRules& Rules, int64 Xp);

	// ---- Gains ----

	/**
	 * How much a use of this challenge teaches someone at Level. 1 = fair; 0 = trivial. Challenge < 0 = fair.
	 * Above MasteryLevel, anything at least as hard as MasteryLevel stays fair, so masters never run out of world.
	 */
	static float ChallengeMultiplier(const FDASkillRules& Rules, int32 Level, float Challenge, int32 MasteryLevel = MAX_int32);

	/** The share of experience a use still gives at Level: 1 up to MasteryLevel, then shrinking but never 0. */
	static float MasteryGainMultiplier(const FDASkillRules& Rules, int32 MasteryLevel, int32 Level);

	/** How far, in cm, each effective Acrobatics level lifts the highest ledge a character can reach. */
	static constexpr float ClimbReachPerLevel = 0.45f;

	/**
	 * How hard a climb of Height cm is, on the skill's own scale: BaseChallenge for anything a novice can reach
	 * (BaseReach), otherwise the level it takes to reach it. So the highest ledge you can manage is always fair practice.
	 */
	static float ClimbChallenge(float Height, float BaseReach, float BaseChallenge);

	/** Skill points held: levels above 1 summed over the skills the catalog knows. */
	static int32 TotalPoints(const FDASkillSet& Set, const FDASkillCatalog& Catalog);

	/**
	 * Applies one use. Every skill trained by the use gains once, after the challenge, repeat, fatigue and spacing
	 * rules (the last three only with a tracker). A gain that would pass the total cap takes levels from skills set
	 * to Lower; with none, experience stops just short of the next level. Returns one entry per matching skill.
	 */
	static TArray<FDASkillGain> RecordUse(FDASkillSet& Set, FDASkillGainTracker* Tracker, const FDASkillCatalog& Catalog,
		const FDASkillRules& Rules, const FDASkillUse& Use);

	/**
	 * Rusts skills unused for longer than the grace period: experience above the mastery level halves every
	 * RustHalfLifeDays, whatever the skill's lock. Calling it often or rarely gives the same result. Call it before
	 * RecordUse, which marks the skill as used now. Returns the skills whose level fell.
	 */
	static TArray<FName> ApplyRust(FDASkillSet& Set, const FDASkillCatalog& Catalog, const FDASkillRules& Rules, int64 NowUnix);

	/** Sets how a skill gains and whether it gives way under a total cap. False (and no change) for a skill the catalog doesn't know. */
	static bool SetLock(FDASkillSet& Set, const FDASkillCatalog& Catalog, FName SkillId, EDASkillLock Lock);

	/**
	 * Makes a loaded or received set consistent: levels recomputed from experience, experience clamped to
	 * LevelLimit, negative experience and duplicate entries dropped. Skills the catalog doesn't know are kept unchanged,
	 * so removing a skill asset never wipes anyone's progress. Points above a lowered cap are kept too; gains just
	 * stop until there is room.
	 */
	static void Sanitize(FDASkillSet& Set, const FDASkillCatalog& Catalog, const FDASkillRules& Rules);

	// ---- Effects ----

	/**
	 * How much of a skill's effects Level gives: 0 at level 1, 1 at the mastery level (linear between), then rising
	 * ever more slowly toward 1 + MasteryMaxExtraEffect. Everything that turns a level into strength goes through this.
	 */
	static float EffectFraction(const FDASkillSpec& Spec, const FDASkillRules& Rules, int32 Level);

	/** One effect of one skill at Level: its AtMastery value x EffectFraction. */
	static float EffectAtLevel(const FDASkillSpec& Spec, const FDASkillRules& Rules, EDASkillEffect Effect, int32 Level);

	/** An effect for a use: summed over every skill the use trains. */
	static float EffectForUse(const FDASkillSet& Set, const FDASkillCatalog& Catalog, const FDASkillRules& Rules, TConstArrayView<FName> Activities, EDASkillEffect Effect);

	/** 1 + Effect, never below 0.1, for damage, stamina and craft time. */
	static float MultiplierForUse(const FDASkillSet& Set, const FDASkillCatalog& Catalog, const FDASkillRules& Rules, TConstArrayView<FName> Activities, EDASkillEffect Effect);

	/** Count plus the yield bonus: the whole part always, the fraction when Roll01 < fraction. Never fewer than Count. */
	static int32 ScaleYield(int32 Count, float Bonus, float Roll01);
};
