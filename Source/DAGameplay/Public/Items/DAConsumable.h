// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Items/DAItemTypes.h"
#include "DAConsumable.generated.h"

class UAbilitySystemComponent;

/** What sort of thing using the item is. Each sort has its own cooldown, so a meal never delays a salve. */
UENUM(BlueprintType)
enum class EDAConsumableKind : uint8
{
	/** Cannot be used up. */
	None,
	/** Bandages, poultices and salves: heal at once and lift ailments. */
	Remedy,
	/** Meals: give stamina back at once and may leave a buff. Only the latest meal's buff lasts. */
	Food,
};

/** What one unit of an item does to the player who uses it. Lives on UDAItemDefinition. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAConsumableStats
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable")
	EDAConsumableKind Kind = EDAConsumableKind::None;

	/** Health given at once. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable", meta = (ClampMin = "0.0"))
	float Heal = 0.f;

	/** Stamina given at once. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable", meta = (ClampMin = "0.0"))
	float Stamina = 0.f;

	/** Every active gameplay effect that grants one of these State.Ailment tags is removed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable", meta = (Categories = "State.Ailment"))
	FGameplayTagContainer Cures;

	/** How long the three bonuses below last. 0 = no buff. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable|Buff", meta = (ClampMin = "0.0", Units = "s"))
	float BuffSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable|Buff", meta = (ClampMin = "0.0"))
	float BuffMaxHealth = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable|Buff", meta = (ClampMin = "0.0"))
	float BuffMaxStamina = 0.f;

	/** Extra stamina regained per second. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable|Buff", meta = (ClampMin = "0.0"))
	float BuffStaminaRegen = 0.f;

	/** A hot meal: drives out the cold at once and keeps the eater warm this long. 0 = not hot. How warm: Project Settings > DarkAge Weather. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable|Warmth", meta = (ClampMin = "0.0", Units = "s"))
	float WarmSeconds = 0.f;

	/** Seconds before another item of the same Kind can be used. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Consumable", meta = (ClampMin = "0.0", Units = "s"))
	float CooldownSeconds = 0.f;

	bool IsUsable() const { return Kind != EDAConsumableKind::None; }
	bool HasBuff() const { return BuffSeconds > 0.f && (BuffMaxHealth > 0.f || BuffMaxStamina > 0.f || BuffStaminaRegen > 0.f); }
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FDAOnConsumedNative, UAbilitySystemComponent& /*User*/, const FDAConsumableStats& /*Stats*/);

/** The rules for using an item up. UDAInventoryComponent takes the item; these decide whether it may and what it does. */
struct DAGAMEPLAY_API FDAConsumables
{
	/**
	 * Starter numbers for an item defined in code or in Items.json: the item's own entry if it has one, otherwise a
	 * plain snack for anything tagged Item.Food that is light enough to be one meal. An item with neither is not usable.
	 */
	static FDAConsumableStats MakePreset(FName ItemId, const FGameplayTagContainer& ItemTags, float Weight);

	/** Success if using this now would do something for ASC's owner, otherwise why not. Changes nothing. */
	static EDAInventoryResult CanUse(const UAbilitySystemComponent& ASC, const FDAConsumableStats& Stats);

	/** Server: heals, cures, feeds and buffs. Call CanUse first. */
	static void ServerApply(UAbilitySystemComponent& ASC, const FDAConsumableStats& Stats);

	/** Server: something was just used up, after its effects went on. Shared by every world in the process, so check the user's. */
	static FDAOnConsumedNative OnConsumedNative;
};
