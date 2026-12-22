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

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDADiceRollEvent, const FDADiceRollResult&, Result);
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
	FDADnDModeChangedEvent OnDnDModeChanged;

private:
	UPROPERTY(Config)
	bool bDnDRollsEnabled = true;
};
