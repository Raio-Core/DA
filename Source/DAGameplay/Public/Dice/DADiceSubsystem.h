// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DADiceSubsystem.generated.h"

UENUM(BlueprintType)
enum class EDADiceRollMode : uint8
{
	Normal,
	Advantage,
	Disadvantage,
};

USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADiceRollResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	int32 RawD20 = 10;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	int32 SecondD20 = 0;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	int32 Modifier = 0;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	int32 Total = 10;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	int32 DifficultyClass = 10;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	EDADiceRollMode RollMode = EDADiceRollMode::Normal;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	bool bCriticalSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	bool bCriticalFailure = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	FString ContextLabel;

	FString FormatSummary() const;
};

/** High-precision curved 3d88 (3..264) roll result for MMO skills, crafting, and economy checks. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAFineRollResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	int32 Raw264 = 132;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	int32 Second264 = 0;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	int32 Modifier = 0;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	int32 Total = 132;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	int32 DifficultyClass = 132;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	int32 Margin = 0;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	EDADiceRollMode RollMode = EDADiceRollMode::Normal;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	bool bCriticalSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	bool bCriticalFailure = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "DarkAge|Dice")
	FString ContextLabel;

	FString FormatSummary() const;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDADiceRollEvent, const FDADiceRollResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAFineDiceRollEvent, const FDAFineRollResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDADnDModeChangedEvent, bool, bEnabled);

/**
 * D&D-style d20 randomness subsystem, toggleable at runtime (Settings panel or `da.DnDRolls 0/1`).
 * Used by combat damage execution, acrobatics vault/mantle checks, gathering/crafting rolls, and /roll commands.
 */
UCLASS(Config = Game)
class DAGAMEPLAY_API UDADiceSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UDADiceSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintCallable, Category = "DarkAge|Dice")
	void SetDnDRollsEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "DarkAge|Dice")
	bool IsDnDRollsEnabled() const { return bDnDRollsEnabled; }

	UFUNCTION(BlueprintCallable, Category = "DarkAge|Dice")
	bool ToggleDnDRolls();

	/** Pure d20 roll helper (deterministic when OptionalStream is supplied). */
	static FDADiceRollResult RollD20(int32 Modifier, int32 DifficultyClass,
		EDADiceRollMode Mode = EDADiceRollMode::Normal, const FString& ContextLabel = TEXT(""),
		FRandomStream* OptionalStream = nullptr);

	/** Pure NdS+M dice roller (e.g. 2d6+3). */
	static int32 RollDice(int32 Count, int32 Sides, int32 Modifier = 0, FRandomStream* OptionalStream = nullptr);

	/** High-precision curved 3d88 (3..264) roll for MMO skills, crafting, and economy checks. */
	static FDAFineRollResult RollCurved264(int32 Modifier, int32 DifficultyClass,
		EDADiceRollMode Mode = EDADiceRollMode::Normal, const FString& ContextLabel = TEXT(""),
		FRandomStream* OptionalStream = nullptr);

	/** High-precision curved 4d250 (4..1000, 0.1% resolution) roll for crafting, economy, and skill checks. */
	static FDAFineRollResult RollCurved1000(int32 Modifier, int32 DifficultyClass,
		EDADiceRollMode Mode = EDADiceRollMode::Normal, const FString& ContextLabel = TEXT(""),
		FRandomStream* OptionalStream = nullptr);

	/** Ultra-high-precision curved 5d2000 (5..10000, 0.01% basis-point resolution) roll for rare loot & masterwork checks. */
	static FDAFineRollResult RollPrecision10000(int32 Modifier, int32 DifficultyClass,
		EDADiceRollMode Mode = EDADiceRollMode::Normal, const FString& ContextLabel = TEXT(""),
		FRandomStream* OptionalStream = nullptr);

	/** Shared multi-die curved roll helper (DieCount d DieSides). */
	static FDAFineRollResult RollCurvedMulti(int32 DieCount, int32 DieSides, int32 CritThreshold, int32 FumbleThreshold,
		int32 Modifier, int32 DifficultyClass, EDADiceRollMode Mode = EDADiceRollMode::Normal,
		const FString& ContextLabel = TEXT(""), FRandomStream* OptionalStream = nullptr);

	/** Converts a tabletop d20 DC (1..30) into a 264-scale DC (10..264). */
	UFUNCTION(BlueprintPure, Category = "DarkAge|Dice")
	static int32 ConvertD20ToDC264(int32 D20DC);

	/** Converts a tabletop d20 DC (1..30) into a 1000-scale DC (25..1000). */
	UFUNCTION(BlueprintPure, Category = "DarkAge|Dice")
	static int32 ConvertD20ToDC1000(int32 D20DC);

	/** Rolls a curved 3d88 (264-scale) skill check and broadcasts OnFineDiceRoll. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|Dice")
	FDAFineRollResult PerformFineSkillCheck(const FString& ContextLabel, int32 Modifier, int32 DifficultyClass,
		EDADiceRollMode Mode = EDADiceRollMode::Normal);

	/** Parses expressions like "1d20+3", "2d6-1", "d20". Returns false on invalid format. */
	static bool TryParseAndRoll(const FString& Expression, FString& OutFormatted, int32& OutTotal,
		FRandomStream* OptionalStream = nullptr);

	/** Rolls a d20 skill check and broadcasts OnDiceRoll when D&D mode is active. */
	UFUNCTION(BlueprintCallable, Category = "DarkAge|Dice")
	FDADiceRollResult PerformSkillCheck(const FString& ContextLabel, int32 Modifier, int32 DifficultyClass,
		EDADiceRollMode Mode = EDADiceRollMode::Normal);

	UPROPERTY(BlueprintAssignable, Category = "DarkAge|Dice")
	FDADiceRollEvent OnDiceRoll;

	UPROPERTY(BlueprintAssignable, Category = "DarkAge|Dice")
	FDAFineDiceRollEvent OnFineDiceRoll;

	UPROPERTY(BlueprintAssignable, Category = "DarkAge|Dice")
	FDADnDModeChangedEvent OnDnDModeChanged;

private:
	UPROPERTY(Config)
	bool bDnDRollsEnabled = true;
};
