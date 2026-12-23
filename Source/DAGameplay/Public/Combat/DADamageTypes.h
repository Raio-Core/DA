// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Items/DAWeaponTypes.h"
#include "DADamageTypes.generated.h"

class FDAItemCatalog;

/**
 * Percent of each damage type turned aside. 50 = half gets through, 0 = all of it, -25 = a quarter more than all of it.
 * Used for armour classes, single items, kinds of creature and single enemies; what applies to one target adds up.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADamageResistances
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resistances", meta = (DisplayName = "Slashing", ClampMin = "-100.0", ClampMax = "100.0"))
	float Slash = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resistances", meta = (DisplayName = "Piercing", ClampMin = "-100.0", ClampMax = "100.0"))
	float Pierce = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resistances", meta = (DisplayName = "Bludgeoning", ClampMin = "-100.0", ClampMax = "100.0"))
	float Blunt = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resistances", meta = (ClampMin = "-100.0", ClampMax = "100.0"))
	float Arcane = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resistances", meta = (ClampMin = "-100.0", ClampMax = "100.0"))
	float Fire = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resistances", meta = (ClampMin = "-100.0", ClampMax = "100.0"))
	float Cold = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resistances", meta = (ClampMin = "-100.0", ClampMax = "100.0"))
	float Rot = 0.f;

	static FDADamageResistances Make(float InSlash, float InPierce, float InBlunt, float InArcane, float InFire, float InCold, float InRot);

	float Get(EDADamageType Type) const;

	/** Adds Other's percentages, each multiplied by Scale. */
	void Add(const FDADamageResistances& Other, float Scale = 1.f);
};

/** One damage type: how hard it hits overall, and what a weapon of this type does on the side. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADamageTypeRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Type")
	EDADamageType Type = EDADamageType::Slash;

	/** Multiplies all damage of this type, whoever deals it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Type", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float DamageScale = 1.f;

	/**
	 * The minor type of a weapon that deals this one but is not of its kind's usual type (a mace counts as an axe that
	 * bludgeons). Weapon kinds below come first.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Type")
	EDADamageType MinorType = EDADamageType::Pierce;

	/** Share of such a weapon's damage dealt as its minor type. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Type", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float MinorShare = 0.f;
};

/** The damage types of one kind of weapon. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAWeaponDamageRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	EDAWeaponKind Kind = EDAWeaponKind::Sword;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	EDADamageType PrimaryType = EDADamageType::Slash;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	EDADamageType MinorType = EDADamageType::Pierce;

	/** Share of the weapon's damage dealt as its minor type; the rest is the primary type. 0 = no minor type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float MinorShare = 0.f;
};

/** What one class of armour turns aside where it covers the body. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAArmourResistanceRow
{
	GENERATED_BODY()

	/** None = bare skin, and any part of the body with no armour on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armour")
	EDAArmourClass Armour = EDAArmourClass::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armour", meta = (ShowOnlyInnerProperties))
	FDADamageResistances Resistances;
};

/** How much of the body gear in one slot covers. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAArmourCoverageRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armour", meta = (Categories = "Equip.Slot"))
	FGameplayTag Slot;

	/** Share of the wearer's resistance this slot decides. All slots together should come to 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armour", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Coverage = 0.f;
};

/** What a kind of creature resists by nature, on top of its armour class (hide, mail, plate). */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACreatureResistanceRow
{
	GENERATED_BODY()

	/**
	 * An enemy ID (Enemy_Skeleton) or an enemy faction (Undead, Rootrot, Wildlife). An ID's row replaces its faction's.
	 * Anything touched by the Rootrot uses the Rootrot row unless its ID has one.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature")
	FName Creature;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Creature", meta = (ShowOnlyInnerProperties))
	FDADamageResistances Resistances;
};

/**
 * Project Settings > Game > DarkAge Combat > Damage Types. The constructor fills in the game's starting numbers.
 * Weapons take their types when the item catalog loads and gear its resistances when it is put on, so restart play after a change.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADamageTypeSettings
{
	GENERATED_BODY()

	FDADamageTypeSettings();

	static const FDADamageTypeSettings& Get();

	/** Off = the type of a blow changes nothing: no resistances, no weaknesses, no scales. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types")
	bool bDamageTypesMatter = true;

	/** Off = every blow is all of its primary type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (EditCondition = "bDamageTypesMatter"))
	bool bMinorTypes = true;

	/** Off = enemy attacks have no type, so armour class and resistances do nothing against them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (EditCondition = "bDamageTypesMatter"))
	bool bEnemyAttacksHaveTypes = true;

	/** A target's total resistance to a type is kept between these. Below 100, so nothing is ever immune. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float MaxResistance = 85.f;

	/** -100 = the worst weakness doubles the damage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (ClampMin = "-100.0", ClampMax = "0.0"))
	float MinResistance = -100.f;

	/** One row for each damage type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (TitleProperty = "Type"))
	TArray<FDADamageTypeRow> Types;

	/** One row for each kind of weapon. Applies to code and world-content weapons; a weapon asset has its own types. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (TitleProperty = "Kind"))
	TArray<FDAWeaponDamageRow> Weapons;

	/** One row for each armour class. An item can add its own resistances to its class's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (TitleProperty = "Armour"))
	TArray<FDAArmourResistanceRow> ArmourResistances;

	/** Which slots cover how much. A slot not listed covers nothing (shields work through the guard instead). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (TitleProperty = "Slot"))
	TArray<FDAArmourCoverageRow> ArmourCoverage;

	/** Natural resistances by enemy ID or faction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (TitleProperty = "Creature"))
	TArray<FDACreatureResistanceRow> CreatureResistances;

	const FDADamageTypeRow* FindType(EDADamageType Type) const;
	const FDAWeaponDamageRow* FindWeapon(EDAWeaponKind Kind) const;
	/** A missing row resists nothing. */
	FDADamageResistances GetArmour(EDAArmourClass Armour) const;
	float GetCoverage(const FGameplayTag& EquipSlot) const;
};

/** Damage type and resistance rules as pure functions, so the balance is testable without a world. */
struct DAGAMEPLAY_API FDADamageRules
{
	/** Every damage type, for loops. */
	static TConstArrayView<EDADamageType> AllTypes();

	/**
	 * Gives a weapon its primary and minor type from the settings. Primary overrides the kind's usual type (a mace is an
	 * axe that bludgeons); the minor type then comes from that damage type's row.
	 */
	static void SetWeaponTypes(FDAWeaponStats& Stats, const FDADamageTypeSettings& Settings, TOptional<EDADamageType> Primary = {});

	/** What multiplies a blow of one or two types against Resistances. Always 1 when damage types are switched off. */
	static float HitMultiplier(EDADamageType Primary, EDADamageType Minor, float MinorShare,
		const FDADamageResistances& Resistances, const FDADamageTypeSettings& Settings);

	/**
	 * What the given worn items resist together: each slot's share of its armour class, bare skin for what is uncovered,
	 * plus every item's own resistances in full.
	 */
	static FDADamageResistances WornResistances(const FDAItemCatalog& Catalog, TConstArrayView<FName> ItemIds, const FDADamageTypeSettings& Settings);

	/**
	 * What an enemy resists: its armour class over the whole body, the first of Names with a row in the creature table
	 * (most specific first), and its own.
	 */
	static FDADamageResistances CreatureResistances(EDAArmourClass Armour, TConstArrayView<FName> Names,
		const FDADamageResistances& Own, const FDADamageTypeSettings& Settings);
};
