// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "DAWeaponTypes.generated.h"

class FDAItemCatalog;
class UAnimMontage;

/**
 * What a blow does. Each weapon deals a primary type and usually some of a minor one; armour and creatures take some
 * types better than others (FDADamageTypeSettings, Project Settings > DarkAge Combat > Damage Types). There are no classes: what you carry decides how you fight.
 */
UENUM(BlueprintType)
enum class EDADamageType : uint8
{
	/** Edges: daggers, swords, axes. Bites deep into bare skin and cloth, skids off mail and plate. */
	Slash UMETA(DisplayName = "Slashing"),
	/** Points: spears, arrows. Finds the gaps in leather and mail; turned by plate. */
	Pierce UMETA(DisplayName = "Piercing"),
	/** Weight: staves, clubs, hooves. Bruises through anything; best against plate. */
	Blunt UMETA(DisplayName = "Bludgeoning"),
	/** Hollow Art and other workings. Armour does nothing for or against it. */
	Arcane,
	/** Torches, pyres, burning pitch. Drives the Rootrot down. */
	Fire,
	/** Winter, and the touch of the barrow dead. Wool and leather keep it out; metal does not. */
	Cold,
	/** The Rootrot's grey water and whatever else kills living flesh by touching it. */
	Rot UMETA(DisplayName = "Rot / Necrotic"),
};

/** The heaviest armour a target wears, from bare skin to plate. Animals' hides count as Leather, bears' as Mail. */
UENUM(BlueprintType)
enum class EDAArmourClass : uint8
{
	None,
	Cloth,
	Leather,
	Mail,
	Plate,
};

/** What a body is made of, which decides what flies off it when it is struck. */
UENUM(BlueprintType)
enum class EDABodySurface : uint8
{
	/** People. Bleeds; mail and plate throw sparks. */
	Flesh,
	/** Animals. Bleeds, and never sparks, however tough the coat. */
	Hide,
	/** The dry dead. */
	Bone,
	/** Roots and other growing things. */
	Wood,
};

/** The family a weapon belongs to. Picks the animation set and the default tuning; the numbers live on the item. */
UENUM(BlueprintType)
enum class EDAWeaponKind : uint8
{
	Unarmed,
	Dagger,
	Sword,
	Axe,
	Spear,
	Bow,
	Staff,
};

/**
 * How a weapon fights. Lives on its item definition (UDAItemDefinition::Weapon) so a designer tunes it per item;
 * FDAWeaponRules::MakePreset gives sensible starting numbers for each kind.
 *
 * Server authority: the server reads these from its own catalog for the item it knows is wielded. Nothing the client
 * sends picks the numbers.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAWeaponStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	EDAWeaponKind Kind = EDAWeaponKind::Unarmed;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	EDADamageType DamageType = EDADamageType::Blunt;

	/** Most of a blow is always its primary type. */
	static constexpr float MaxMinorDamageShare = 0.5f;

	/** A second type dealt by the same blow: a sword's point, an axe's weight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (EditCondition = "MinorDamageShare > 0"))
	EDADamageType MinorDamageType = EDADamageType::Pierce;

	/** Share of the damage dealt as the minor type; the rest is DamageType. 0 = no minor type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float MinorDamageShare = 0.f;

	/** Damage of one hit before crits, armour and damage reduction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0.0"))
	float BaseDamage = 8.f;

	/** Melee: how far in front of the capsule the sweep reaches. Ranged: how far the shot flies. In cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "50.0", Units = "cm"))
	float Reach = 120.f;

	/** Radius of the sweep (melee) or of the shot (ranged), in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1.0", Units = "cm"))
	float Radius = 50.f;

	/** Seconds from the start of the swing to the moment it lands (or the shot leaves). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0.05", Units = "s"))
	float HitDelay = 0.3f;

	/** Seconds the whole swing takes; the next one cannot start before. Must be at least HitDelay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0.1", Units = "s"))
	float SwingDuration = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0.0"))
	float StaminaCost = 6.f;

	/** Ranged weapons trace a shot along the aim instead of sweeping in front of the body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	bool bRanged = false;

	/** Item one shot uses up, taken by the server from the wielder's own inventory (arrows for a bow). None = no ammo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (EditCondition = "bRanged"))
	FName AmmoItemId;

	/** Ballistic projectile speed in cm/s for ranged weapons. 0 uses instant hitscan. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (EditCondition = "bRanged", ClampMin = "0.0", Units = "cm/s"))
	float ProjectileSpeed = 0.f;

	/** Cosmetic swing or draw. Empty = the ability's own montage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	TSoftObjectPtr<UAnimMontage> Montage;

	/** Damage per second of SwingDuration, before armour. For tooltips and balance checks. */
	float DamagePerSecond() const { return SwingDuration > 0.f ? BaseDamage / SwingDuration : 0.f; }
};

/** Weapon and armour rules as pure functions, so the balance is testable without a world. */
struct DAGAMEPLAY_API FDAWeaponRules
{
	/**
	 * How much of a blow of Type gets through Armour covering the whole body (1 = all of it), from the armour table in
	 * Project Settings > DarkAge Combat > Damage Types. For a real wearer or creature use FDADamageRules.
	 */
	static float ArmourMultiplier(EDADamageType Type, EDAArmourClass Armour);

	/** Starting numbers for a kind of weapon, with its damage types from the settings. Designers tune from here on the item. */
	static FDAWeaponStats MakePreset(EDAWeaponKind Kind);

	/** Empty if the stats are usable, otherwise the first problem. */
	static FString Validate(const FDAWeaponStats& Stats);

	/** The tag that marks a damage spec with its type (Damage.Type.Slash, ...). */
	static FGameplayTag DamageTypeTag(EDADamageType Type);

	/** The damage type named in Tags, or false if none is. */
	static bool FindDamageType(const FGameplayTagContainer& Tags, EDADamageType& OutType);

	/** The tag that marks a wearer's heaviest armour (Armour.Class.Plate, ...). None has no tag. */
	static FGameplayTag ArmourClassTag(EDAArmourClass Armour);

	/** The heaviest armour named in Tags, None if there is none. */
	static EDAArmourClass ArmourFromTags(const FGameplayTagContainer& Tags);

	/** The heaviest ArmourClass among the given items. Unknown items count as None. */
	static EDAArmourClass HeaviestArmour(const FDAItemCatalog& Catalog, TConstArrayView<FName> ItemIds);
};
