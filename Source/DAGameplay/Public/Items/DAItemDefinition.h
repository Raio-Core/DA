// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Items/DAConsumable.h"
#include "Items/DAConsumableTypes.h"
#include "Items/DAItemTypes.h"
#include "Items/DAWeaponTypes.h"
#include "DAItemDefinition.generated.h"

class UTexture2D;
class UGameplayEffect;

/**
 * One kind of item. Players and NPCs share these definitions; nothing about an item lives on an actor.
 *
 * Identity: the item's ID is its Asset Manager primary asset name (the asset's name), e.g. "Item_IronIngot".
 * Inventories, saves and the server simulation store that ID, never an object pointer.
 * Once an item ships, do not rename its asset. If you must, add a PrimaryAssetIdRedirects entry
 * under [/Script/Engine.AssetManagerSettings] so old IDs keep resolving.
 */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDAItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Primary asset type registered in DefaultGame.ini. */
	static const FPrimaryAssetType ItemAssetType;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** The stable ID stored in inventories and saves. */
	UFUNCTION(BlueprintPure, Category = "Item")
	FName GetItemId() const { return GetFName(); }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Display")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Display", meta = (MultiLine = "true"))
	FText Description;

	/** Soft so a dedicated server never loads UI textures. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Display")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Most items of this kind one inventory slot can hold. 1 = does not stack. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Rules", meta = (ClampMin = "1", UIMin = "1"))
	int32 MaxStack = 1;

	/** Weight of a single item. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Rules", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float Weight = 0.f;

	/** Free-form classification (Item.Material.Ore, Item.Gear.Weapon, ...). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Rules")
	FGameplayTagContainer ItemTags;

	/** Can be placed in one of the three Tether slots, which never drop on death. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Rules")
	bool bTetherEligible = false;

	// ---- Perishing ----

	/**
	 * World hours (the simulation's clock, not real time) a stack lasts before it goes bad. 0 = keeps forever.
	 * The server's perishables pass turns the oldest units into SpoilsInto (or removes them if that is None).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Rules", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float SpoilsAfterWorldHours = 0.f;

	/** What a spoiled unit becomes. None = it rots away to nothing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Rules")
	FName SpoilsInto;

	UFUNCTION(BlueprintPure, Category = "Item")
	bool IsPerishable() const { return SpoilsAfterWorldHours > 0.f; }

	// ---- Using it up ----

	/** What eating or applying one unit does. Kind None = it cannot be used. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Consumable")
	FDAConsumableStats Consumable;

	// ---- Equipment ----

	/** What kind of gear this is (Equip.Slot.Head, Equip.Slot.MainHand, ...). Empty means it cannot be worn. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Equipment", meta = (Categories = "Equip.Slot"))
	FGameplayTag EquipSlot;

	/**
	 * Gear stats. Each must be an Infinite gameplay effect; the server applies them to the wearer's ability system
	 * when the item is equipped and removes them when it comes off. Gear, not class, defines a character's role.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Equipment")
	TArray<TSubclassOf<UGameplayEffect>> EquippedEffects;

	/** Level passed to EquippedEffects, for curve-driven magnitudes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Equipment", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float EquippedEffectLevel = 1.f;

	UFUNCTION(BlueprintPure, Category = "Item")
	bool IsEquippable() const { return EquipSlot.IsValid(); }

	// ---- Weapon and armour ----

	/** Wielded in the main hand, this item is a weapon: the server's melee and ranged attacks use Weapon below. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Weapon")
	bool bIsWeapon = false;

	/** How the weapon fights. Start from FDAWeaponRules::MakePreset for its kind. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Weapon", meta = (EditCondition = "bIsWeapon"))
	FDAWeaponStats Weapon;

	/** Worn, this item counts as armour of this class. The wearer's heaviest piece decides how blows land on them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Armour")
	EDAArmourClass ArmourClass = EDAArmourClass::None;

	/** Maximum durability when worn (0 = indestructible). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Equipment", meta = (ClampMin = "0", UIMin = "0"))
	int32 MaxDurability = 100;

	/**
	 * What repairing this item from broken to new costs, before the smith's skill. Empty = a share of the recipe that
	 * makes it (Project Settings > Game > DarkAge Combat > Repair).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Equipment", meta = (EditCondition = "MaxDurability > 0"))
	TArray<FDAItemAmount> RepairMaterials;

	// ---- Consumable ----

	/** True when this item can be consumed from the inventory (food buff, potion, bandage). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Consumable")
	bool bIsConsumable = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Consumable", meta = (EditCondition = "bIsConsumable"))
	FDAConsumableStats Consumable;
};
