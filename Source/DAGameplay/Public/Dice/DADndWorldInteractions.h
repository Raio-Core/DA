// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dice/DADiceSubsystem.h"
#include "Economy/DACoinPurse.h"
#include "DADndWorldInteractions.generated.h"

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
