// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Items/DAWeaponTypes.h"
#include "DADamageTypes.generated.h"

class FDAItemCatalog;

/**
 * Percent of each damage type turned aside. 50 = half gets through, 0 = all of it, -25 = a quarter more than all of it.
 * Used for armour classes, bodies, single items, kinds of creature and single enemies; what applies to one target adds up.
 * A table row base only so that FDAResistanceRow gets one column a type.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADamageResistances : public FTableRowBase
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

/**
 * A row of the armour, body and creature resistance tables. What the row's name must be depends on the table, see
 * FDADamageTypeSettings.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAResistanceRow : public FDADamageResistances
{
	GENERATED_BODY()

	/** For whoever tunes the table. The game ignores it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resistances")
	FString Notes;
};

/**
 * A row of the damage type table: how hard the type hits overall, and what a weapon of this type does on the side.
 * The row's name is the type as the code spells it: Slash, Pierce, Blunt, Arcane, Fire, Cold, Rot.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADamageTypeRow : public FTableRowBase
{
	GENERATED_BODY()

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

/**
 * Project Settings > Game > DarkAge Combat > Damage Types. The numbers for types, armour, bodies and creatures come from
 * four data tables named there; the constructor fills in the starting numbers, used until the tables exist.
 * Weapons take their types when the item catalog loads and gear its resistances when it is put on, so restart play after a change.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADamageTypeSettings
{
	GENERATED_BODY()

	FDADamageTypeSettings();

	/** The project's settings with its data tables read in. Game thread only; don't keep the reference. */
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

	/** Off = what a body is made of (flesh, hide, bone, wood) resists nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (EditCondition = "bDamageTypesMatter"))
	bool bBodiesResist = true;

	/** A target's total resistance to a type is kept between these. Below 100, so nothing is ever immune. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float MaxResistance = 85.f;

	/** -100 = the worst weakness doubles the damage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (ClampMin = "-100.0", ClampMax = "0.0"))
	float MinResistance = -100.f;

	/** Damage types. Rows: Slash, Pierce, Blunt, Arcane, Fire, Cold, Rot. A row left out keeps its starting numbers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types|Tables", meta = (RequiredAssetDataTags = "RowStructure=/Script/DAGameplay.DADamageTypeRow"))
	TSoftObjectPtr<UDataTable> TypeTable;

	/**
	 * Armour classes. Rows: Bare (skin, and any part of the body with no armour on it), Cloth, Leather (animal hides too), Mail,
	 * Plate. A row left out keeps its starting numbers.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types|Tables", meta = (RequiredAssetDataTags = "RowStructure=/Script/DAGameplay.DAResistanceRow"))
	TSoftObjectPtr<UDataTable> ArmourTable;

	/** What bodies are made of, under any armour. Rows: Flesh, Hide, Bone, Wood. A row left out keeps its starting numbers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types|Tables", meta = (RequiredAssetDataTags = "RowStructure=/Script/DAGameplay.DAResistanceRow"))
	TSoftObjectPtr<UDataTable> BodyTable;

	/**
	 * Kinds of creature, on top of their armour class and body. Rows are enemy IDs (Enemy_Skeleton) or factions (Undead, Rootrot);
	 * an ID's row replaces its faction's. Anything touched by the Rootrot uses the Rootrot row unless its ID has one.
	 * The table replaces the starting list as a whole, so a row can be deleted.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types|Tables", meta = (RequiredAssetDataTags = "RowStructure=/Script/DAGameplay.DAResistanceRow"))
	TSoftObjectPtr<UDataTable> CreatureTable;

	/** One row for each kind of weapon. Applies to code and world-content weapons; a weapon asset has its own types. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (TitleProperty = "Kind"))
	TArray<FDAWeaponDamageRow> Weapons;

	/** Which slots cover how much. A slot not listed covers nothing (shields work through the guard instead). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage Types", meta = (TitleProperty = "Slot"))
	TArray<FDAArmourCoverageRow> ArmourCoverage;

	// What the tables hold, by row. Not saved with the project settings: the tables are the only place to tune them.
	TMap<EDADamageType, FDADamageTypeRow> Types;
	TMap<EDAArmourClass, FDADamageResistances> ArmourResistances;
	TMap<EDABodySurface, FDADamageResistances> BodyResistances;
	TMap<FName, FDADamageResistances> CreatureResistances;

	/**
	 * Reads the tables over what is held now. A null table changes nothing. A table of another row type and rows whose
	 * name means nothing are logged and skipped.
	 */
	void ReadTables(const UDataTable* TypeRows, const UDataTable* ArmourRows, const UDataTable* BodyRows, const UDataTable* CreatureRows);

	const FDADamageTypeRow* FindType(EDADamageType Type) const;
	const FDAWeaponDamageRow* FindWeapon(EDAWeaponKind Kind) const;
	/** A missing row resists nothing. */
	FDADamageResistances GetArmour(EDAArmourClass Armour) const;
	/** Nothing while bBodiesResist is off. */
	FDADamageResistances GetBody(EDABodySurface Body) const;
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
	 * What an enemy resists: its armour class over the whole body, what that body is made of, the first of Names with a row
	 * in the creature table (most specific first), and its own.
	 */
	static FDADamageResistances CreatureResistances(EDAArmourClass Armour, EDABodySurface Body, TConstArrayView<FName> Names,
		const FDADamageResistances& Own, const FDADamageTypeSettings& Settings);
};
