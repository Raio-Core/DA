// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dice/DADiceSubsystem.h"
#include "Economy/DACoinPurse.h"
#include "DADndWorldInteractions.generated.h"

class ADAPlayerState;

/** Numbers shared by every d20 check in the world: how much a skill adds to the roll, and what a try teaches. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAWorldDiceRules
{
	GENERATED_BODY()

	/** Skill levels for each +1 on the d20. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Checks", meta = (ClampMin = "1.0"))
	float SkillLevelsPerPoint = 10.f;

	/** Most a skill can add, so hard checks stay hard however far a skill climbs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Checks", meta = (ClampMin = "0", ClampMax = "30"))
	int32 MaxSkillBonus = 12;

	/** What a failed try teaches, as a share of a successful one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill Checks", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FailedTryTeaches = 0.4f;

	/** The project's rules (Project Settings > DarkAge World Dice). */
	static const FDAWorldDiceRules& Get();

	/** What a skill at Level adds to a d20. Level 1 (untrained) adds nothing. */
	int32 ModifierForLevel(int32 Level) const;

	/** The skill level a check of this difficulty is a fair challenge for: where an 11 on the die succeeds. */
	float ChallengeForDC(int32 DifficultyClass) const;
};

/** Skill checks for a real player: reads their skill, and lets the server teach them from the try. */
struct DAGAMEPLAY_API FDASkillChecks
{
	/** What Player's skill adds to a d20. 0 when SkillId is None or unknown. */
	static int32 ModifierFor(const ADAPlayerState& Player, FName SkillId);

	/** Server only. Records one try at a check. Activity is "Check.<something>"; SourceKey names the lock, spot or trader. */
	static void RecordTry(ADAPlayerState& Player, FName Activity, int32 DifficultyClass, bool bSuccess, FName SourceKey);

	/** "Lockpicking: 12 + 3 = 15 against 14", for the player who rolled. */
	static FText DescribeRoll(const FText& What, const FDADiceRollResult& Roll);
};

USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDALockpickResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	bool bOpened = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	bool bConsumedPick = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	bool bBrokenPick = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	FDADiceRollResult Roll;
};

USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAHaggleResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	bool bSucceeded = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	bool bLockedOut = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	int64 AdjustedPrice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	FDADiceRollResult Roll;
};

USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAFieldTreatResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	bool bSucceeded = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	float HealAmount = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	int32 CleansedStacks = 0;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	FDADiceRollResult Roll;
};

USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDATavernDiceResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	bool bPlayerWon = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	bool bTie = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	int32 PlayerRoll = 0;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	int32 OpponentRoll = 0;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|DnD")
	int64 Wager = 0;
};

/**
 * Pure, deterministic D&D d20 world-interaction and tavern dice rules.
 * Server-authoritative: no client value creates coin or bypasses DC/price bounds.
 */
struct DAGAMEPLAY_API FDADndWorldLogic
{
	static FDALockpickResult TryPickLock(int32 SkillModifier, int32 LockDC,
		EDADiceRollMode Mode = EDADiceRollMode::Normal, FRandomStream* OptionalStream = nullptr);

	/**
	 * Adjusts a merchant buy or sell price via a d20 persuasion check.
	 * When buying, AdjustedPrice is clamped >= BoundPrice (merchant's buy-back floor) to prevent round-trip exploits.
	 * When selling, AdjustedPrice is clamped <= BoundPrice (merchant's sell ceiling).
	 */
	static FDAHaggleResult TryHagglePrice(int64 BasePrice, int64 BoundPrice, bool bBuyingFromMerchant,
		int32 SkillModifier, int32 HaggleDC, EDADiceRollMode Mode = EDADiceRollMode::Normal,
		FRandomStream* OptionalStream = nullptr);

	static FDAFieldTreatResult TryFieldTreat(float BaseHeal, int32 SkillModifier, int32 TreatDC,
		EDADiceRollMode Mode = EDADiceRollMode::Normal, FRandomStream* OptionalStream = nullptr);

	/** Plays one 2d6 tavern dice round between two coin purses, conserving 100% of coin. */
	static FDATavernDiceResult PlayTavernDiceRound(FDACoinPurse& PlayerPurse, FDACoinPurse& OpponentPurse,
		int64 Wager, int64 MaxWager = 500, FRandomStream* OptionalStream = nullptr);
};
