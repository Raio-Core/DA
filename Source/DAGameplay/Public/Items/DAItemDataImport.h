// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DADamageTypes.h"
#include "Items/DAWeaponTypes.h"
#include "DAItemDataImport.generated.h"

class UDAItemDefinition;

/**
 * One item from world content (Content/DarkAge/Data/Items.json, generated from the world pack by
 * scripts/data/import_world_pack.py). Field names match the JSON keys.
 *
 * Weapon numbers are not stored: the item names a weapon kind and the importer starts from FDAWeaponRules::MakePreset,
 * then scales damage, swing time (and stamina with it) and reach. So retuning a weapon kind retunes every item of it.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAItemDataRow
{
	GENERATED_BODY()

	/** Becomes the item ID, e.g. "Item_AshwoodSpear". */
	UPROPERTY(EditAnywhere, Category = "Item") FName Id;
	UPROPERTY(EditAnywhere, Category = "Item") FString Name;
	UPROPERTY(EditAnywhere, Category = "Item") FString Description;
	/** The pack's category (Weapons, Armour, Tools, Crafted Goods, Trade Goods). Informational. */
	UPROPERTY(EditAnywhere, Category = "Item") FString Category;
	UPROPERTY(EditAnywhere, Category = "Item") int32 MaxStack = 1;
	UPROPERTY(EditAnywhere, Category = "Item") float Weight = 1.f;
	/** Gameplay tag names, e.g. "Item.Gear.Weapon". Unknown tags are skipped with a warning. */
	UPROPERTY(EditAnywhere, Category = "Item") TArray<FString> Tags;
	/** "Equip.Slot.MainHand" etc. Empty = not wearable. */
	UPROPERTY(EditAnywhere, Category = "Item") FString EquipSlot;
	/** Unarmed = not a weapon. */
	UPROPERTY(EditAnywhere, Category = "Item") EDAWeaponKind WeaponKind = EDAWeaponKind::Unarmed;
	UPROPERTY(EditAnywhere, Category = "Item") EDADamageType DamageType = EDADamageType::Blunt;
	/** Used only when MinorDamageShare is given. */
	UPROPERTY(EditAnywhere, Category = "Item") EDADamageType MinorDamageType = EDADamageType::Pierce;
	/** 0 to 0.5. Left out (negative) = the minor type and share in Project Settings > DarkAge Combat > Damage Types. */
	UPROPERTY(EditAnywhere, Category = "Item") float MinorDamageShare = -1.f;
	UPROPERTY(EditAnywhere, Category = "Item") float DamageScale = 1.f;
	/** Above 1 is slower: scales hit delay, swing time and stamina cost. */
	UPROPERTY(EditAnywhere, Category = "Item") float SpeedScale = 1.f;
	UPROPERTY(EditAnywhere, Category = "Item") float ReachScale = 1.f;
	UPROPERTY(EditAnywhere, Category = "Item") EDAArmourClass ArmourClass = EDAArmourClass::None;
	/** On top of the armour class, e.g. {"Cold": 10}. Percent. */
	UPROPERTY(EditAnywhere, Category = "Item") FDADamageResistances Resistances;
	/** World hours before a stack spoils. 0 = keeps. */
	UPROPERTY(EditAnywhere, Category = "Item") float SpoilHours = 0.f;
};

/** Reads world-content items. The catalog adds them after assets and code presets, which both win on the same ID. */
namespace DAItemDataImport
{
	/** Parses an Items.json array. Rows with no Id are dropped. False and OutError if it is not a JSON array of items. */
	DAGAMEPLAY_API bool ParseItemsJson(const FString& Json, TArray<FDAItemDataRow>& OutRows, FString& OutError);

	/** Reads the project's Items.json and ItemsExploration.json; empty (with a log line) if missing or bad. */
	DAGAMEPLAY_API TArray<FDAItemDataRow> LoadProjectItems();

	/** The weapon stats a row describes: the kind's preset, scaled and clamped to stay valid. */
	DAGAMEPLAY_API FDAWeaponStats MakeWeaponStats(const FDAItemDataRow& Row);

	/** A new transient definition named Row.Id under Outer. Null if the row has no Id or Outer is null. */
	DAGAMEPLAY_API UDAItemDefinition* CreateItem(const FDAItemDataRow& Row, UObject* Outer);
}
