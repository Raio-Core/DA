// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAConsumableTypes.generated.h"

class UDAItemDefinition;

UENUM(BlueprintType)
enum class EDAConsumableKind : uint8
{
	None,
	Food,
	Potion,
	Bandage
};

/**
 * Tuning for a consumable item (food buffs, potions, bandages).
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAConsumableStats
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable")
	EDAConsumableKind Kind = EDAConsumableKind::None;

	/** Instant health restored on use. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float RestoreHealth = 0.f;

	/** Instant stamina restored on use. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float RestoreStamina = 0.f;

	/** Instant mana restored on use. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float RestoreMana = 0.f;

	/** Timed MaxHealth buff (for Food). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable|Buff", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float BonusMaxHealth = 0.f;

	/** Timed MaxStamina buff (for Food). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable|Buff", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float BonusMaxStamina = 0.f;

	/** Timed StaminaRegenRate buff (for Food). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable|Buff", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float BonusStaminaRegenRate = 0.f;

	/** Duration of timed buffs in seconds (0 = instant only). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable|Buff", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float BuffDurationSeconds = 0.f;

	/** Per-kind cooldown in seconds before another consumable of the same kind can be used. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float CooldownSeconds = 1.5f;

	static FDAConsumableStats MakePreset(EDAConsumableKind Kind);
};

UENUM(BlueprintType)
enum class EDAConsumeResult : uint8
{
	Success,
	NotConsumable,
	OnCooldown,
	BlockedInCombat
};

/**
 * Pure consumable validation rules (testable without a world).
 */
struct DAGAMEPLAY_API FDAConsumableRules
{
public:
	static EDAConsumeResult CanConsume(const UDAItemDefinition* Def, bool bInCombat, double NowSeconds, double CooldownEndSeconds);
	static double ComputeNextCooldownEnd(double NowSeconds, float CooldownSeconds);
};
