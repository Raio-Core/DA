// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "World/DAFableRenownAndCraftQuality.h"
#include "DACraftQuality.generated.h"

struct FRandomStream;

/**
 * How good a craft comes out: one d20 plus the crafter's bonus against the recipe's difficulty. A roll below the
 * difficulty makes a crude piece; nothing is ever lost to a bad roll. Edited in Project Settings > DarkAge Crafting.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACraftQualityRules
{
	GENERATED_BODY()

	/** Off = crafts have no quality: no roll, and the crafting screen shows no chances. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality")
	bool bRollQuality = true;

	/** Only crafts that make gear (something that doesn't stack) roll. Off = every craft rolls, planks included. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality")
	bool bGearOnly = true;

	// ---- Difficulty: Base + required level x weight + craft seconds x weight ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality|Difficulty")
	float BaseDifficulty = 8.f;

	/** Added for each level of the recipe's skill gate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality|Difficulty")
	float DifficultyPerRequiredLevel = 0.1f;

	/** Added for each second the recipe takes, so a cuirass is harder to do well than a dagger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality|Difficulty")
	float DifficultyPerCraftSecond = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality|Difficulty", meta = (ClampMin = "1"))
	int32 MinDifficulty = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality|Difficulty", meta = (ClampMin = "1"))
	int32 MaxDifficulty = 30;

	// ---- Bonus: Base + skill level x weight + the station's own bonus ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality|Bonus")
	float BaseBonus = 0.f;

	/** Added for each effective level in the recipe's skill (flattens out above mastery, like every skill effect). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality|Bonus")
	float BonusPerSkillLevel = 0.1f;

	// ---- Tiers ----

	/** Beat the difficulty by this much for fine work. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality|Tiers", meta = (ClampMin = "0"))
	int32 FineMargin = 5;

	/** Beat the difficulty by this much for a masterwork. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality|Tiers", meta = (ClampMin = "0"))
	int32 MasterworkMargin = 10;

	/** A natural 20 is always a masterwork, whatever the difficulty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality|Tiers")
	bool bNaturalTwentyIsMasterwork = true;

	/** A natural 1 is always crude, however skilled the crafter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quality|Tiers")
	bool bNaturalOneIsCrude = true;
};

/** What a craft's d20 is up against. The server rolls with it and the crafting screen shows its odds. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACraftQualityCheck
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quality")
	int32 Modifier = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Quality")
	int32 Difficulty = 10;
};

/** One finished craft's roll, as the server made it. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACraftQualityRoll
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quality")
	EDACraftQualityTier Tier = EDACraftQualityTier::Standard;

	/** The die itself, 1 to 20. */
	UPROPERTY(BlueprintReadOnly, Category = "Quality")
	int32 NaturalRoll = 10;

	UPROPERTY(BlueprintReadOnly, Category = "Quality")
	FDACraftQualityCheck Check;
};

/** The chance of each tier, 0..1. They add up to 1. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACraftQualityOdds
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quality")
	float Crude = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Quality")
	float Standard = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Quality")
	float Fine = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Quality")
	float Masterwork = 0.f;

	/** Standard or better. */
	float Success() const { return Standard + Fine + Masterwork; }
};

/** The quality rules as pure functions. Roll and OddsFor both go through TierFor, so the screen can't promise wrong odds. */
struct DAGAMEPLAY_API FDACraftQuality
{
	/** Override above 0 replaces the formula (a recipe's own QualityDifficulty). */
	static int32 DifficultyFor(const FDACraftQualityRules& Rules, int32 RequiredLevel, float CraftSeconds, int32 Override = 0);

	static int32 ModifierFor(const FDACraftQualityRules& Rules, float EffectiveSkillLevel, int32 StationBonus = 0);

	static EDACraftQualityTier TierFor(const FDACraftQualityRules& Rules, int32 NaturalRoll, const FDACraftQualityCheck& Check);

	static FDACraftQualityOdds OddsFor(const FDACraftQualityRules& Rules, const FDACraftQualityCheck& Check);

	/** Server. Stream makes it repeatable for tests; null uses the engine's random numbers. */
	static FDACraftQualityRoll Roll(const FDACraftQualityRules& Rules, const FDACraftQualityCheck& Check, FRandomStream* Stream = nullptr);
};
