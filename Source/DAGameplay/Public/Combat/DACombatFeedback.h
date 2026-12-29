// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "Engine/HitResult.h"
#include "Engine/NetSerialization.h"
#include "Items/DAWeaponTypes.h"
#include "DACombatFeedback.generated.h"

class AActor;
class APlayerController;
class UAbilitySystemComponent;
class UCameraShakeBase;
class UFXSystemAsset;
class USoundBase;
enum class EDACombatHitOutcome : uint8;
struct FDACombatHit;

/** What one piece of combat feedback is about. */
UENUM(BlueprintType)
enum class EDAHitFeedbackKind : uint8
{
	Hit,
	Blocked,
	Parried,
	GuardBroken,
	PostureBroken,
	Executed,
	/** An arrow, a heavy miss or a slam meeting the ground or a wall. */
	Ground,
};

/** The effect slots in the settings. */
UENUM(BlueprintType)
enum class EDAFeedbackEffect : uint8
{
	Blood,
	BoneChips,
	WoodChips,
	HitSparks,
	GuardClang,
	GuardThud,
	ParryClang,
	GroundDust,
};

UENUM(BlueprintType)
enum class EDAShakeTier : uint8
{
	None,
	Light,
	Medium,
	Heavy,
};

/** Who sees the damage number of a hit. */
UENUM(BlueprintType)
enum class EDADamageNumberAudience : uint8
{
	/** Only whoever dealt it. */
	Attacker,
	/** Whoever dealt it and whoever took it. */
	AttackerAndTarget,
	/** Everyone near enough to see the hit. */
	Everyone,
};

/** How a damage number moves. */
UENUM(BlueprintType)
enum class EDADamageNumberMotion : uint8
{
	/** Floats straight up. */
	Rise,
	/** Jumps up and to one side, then falls. */
	Arc,
	/** Stays where the hit landed and fades. */
	Still,
};

/** One effect and the sound that goes with it. Either may be empty; a missing pack is skipped quietly. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAFeedbackEffect
{
	GENERATED_BODY()

	/** A Niagara system, or an old Cascade particle system. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	TSoftObjectPtr<UFXSystemAsset> Effect;

	/** Size of this effect, on top of the overall intensity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0.0", UIMax = "4.0"))
	float Scale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	TSoftObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float Volume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0.1", UIMax = "3.0"))
	float Pitch = 1.f;
};

/** One strength of camera shake. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAShakeTierSettings
{
	GENERATED_BODY()

	FDAShakeTierSettings() = default;
	FDAShakeTierSettings(float InDuration, float InDegrees, float InCentimetres, float InFrequency)
		: Duration(InDuration), RotationDegrees(InDegrees), MovementCm(InCentimetres), Frequency(InFrequency)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shake", meta = (ClampMin = "0.0", UIMax = "2.0", Units = "s"))
	float Duration = 0.2f;

	/** Furthest the view turns. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shake", meta = (ClampMin = "0.0", UIMax = "5.0", Units = "deg"))
	float RotationDegrees = 0.5f;

	/** Furthest the camera moves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shake", meta = (ClampMin = "0.0", UIMax = "20.0", Units = "cm"))
	float MovementCm = 1.f;

	/** Swings a second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shake", meta = (ClampMin = "0.1", UIMax = "40.0", Units = "Hz"))
	float Frequency = 18.f;

	/**
	 * Strength over the shake's life: 0 to 1 across is start to end, 1 up is the full turn and movement above.
	 * No keys = strong at once, then a smooth fade.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shake")
	FRuntimeFloatCurve StrengthOverTime;

	/** A camera shake asset to play instead of the values above. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shake")
	TSoftClassPtr<UCameraShakeBase> CustomShake;
};

/** How hard one kind of weapon lands. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAWeaponFeedback
{
	GENERATED_BODY()

	FDAWeaponFeedback() = default;
	FDAWeaponFeedback(EDAShakeTier InLight, EDAShakeTier InHeavy, float InLightWeight, float InHeavyWeight, bool bInMetal)
		: LightShake(InLight), HeavyShake(InHeavy), LightWeight(InLightWeight), HeavyWeight(InHeavyWeight), bMetal(bInMetal)
	{
	}

	/** Camera shake of a light attack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EDAShakeTier LightShake = EDAShakeTier::Light;

	/** Camera shake of a heavy attack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EDAShakeTier HeavyShake = EDAShakeTier::Medium;

	/** Off = blows of this weapon never freeze anyone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	bool bHitStop = true;

	/** How weighty a light attack is, for hit stop: 0 = the lightest blow there is, 1 = the heaviest. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon", meta = (EditCondition = "bHitStop", ClampMin = "0.0", ClampMax = "1.0"))
	float LightWeight = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon", meta = (EditCondition = "bHitStop", ClampMin = "0.0", ClampMax = "1.0"))
	float HeavyWeight = 0.65f;

	/** Rings and sparks on a guard or on mail and plate. Off = it thuds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	bool bMetal = true;
};

/** How a damage number looks. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADamageNumberStyle
{
	GENERATED_BODY()

	FDADamageNumberStyle() = default;
	FDADamageNumberStyle(const FLinearColor& InColour, EDADamageNumberMotion InMotion, float InSizeScale = 1.f)
		: Colour(InColour), SizeScale(InSizeScale), Motion(InMotion)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Number")
	FLinearColor Colour = FLinearColor(0.9f, 0.9f, 0.9f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Number", meta = (ClampMin = "0.1", UIMax = "3.0"))
	float SizeScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Number")
	EDADamageNumberMotion Motion = EDADamageNumberMotion::Rise;
};

/** A row of the damage number table. The row's name is the damage type as the code spells it (Slash, Pierce...), or Other. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADamageNumberRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Number")
	FLinearColor Colour = FLinearColor(0.9f, 0.9f, 0.9f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Number", meta = (ClampMin = "0.1", UIMax = "3.0"))
	float SizeScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage Number")
	EDADamageNumberMotion Motion = EDADamageNumberMotion::Rise;
};

/**
 * What players see, hear and feel when a blow lands. Edited on a UDACombatFeedbackDataAsset, or in Project Settings >
 * Game > DarkAge Combat > Feedback while there is no asset.
 * None of it changes a fight. Read it through Get().
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACombatFeedbackSettings
{
	GENERATED_BODY()

	FDACombatFeedbackSettings();

	/** The values of the feedback asset named in Project Settings, or the project settings' own if there is none. Game thread only. */
	static const FDACombatFeedbackSettings& Get();

	/** Off = the server sends no feedback at all: no effects, shake, hit stop or numbers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback")
	bool bEnabled = true;

	/** Players further from a hit than this are not told about it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback", meta = (ClampMin = "500.0", Units = "cm"))
	float MaxViewDistance = 4000.f;

	// ---- Effects ----

	/** Size of every effect. 0 = no effects, sounds only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects", meta = (ClampMin = "0.0", UIMax = "3.0"))
	float EffectIntensity = 1.f;

	/** Effects of a heavy attack are this many times as big. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects", meta = (ClampMin = "0.0", UIMax = "3.0"))
	float HeavyEffectScale = 1.35f;

	/** Effects of a critical hit are this many times as big. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects", meta = (ClampMin = "0.0", UIMax = "3.0"))
	float CriticalEffectScale = 1.4f;

	/** An effect still playing after this long is told to finish, in case a pack's effect loops. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects", meta = (ClampMin = "0.0", UIMax = "10.0", Units = "s"))
	float MaxEffectSeconds = 1.f;

	/** Off = nothing bleeds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	bool bBlood = true;

	/** Metal weapons strike sparks from people in mail or plate, along with the blood. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	bool bArmourSparks = true;

	/** A heavy melee attack that meets nobody kicks up dust where it comes down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	bool bHeavyMissesHitGround = true;

	/** Enemies' heavy attacks (slams, charges) kick up dust and shake the ground, hit or miss. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	bool bEnemyHeavyHitsGround = true;

	/** A clean hit on a person or an animal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	FDAFeedbackEffect Blood;

	/** A clean hit on a skeleton. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	FDAFeedbackEffect BoneChips;

	/** A clean hit on roots. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	FDAFeedbackEffect WoodChips;

	/** Metal on mail or plate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	FDAFeedbackEffect HitSparks;

	/** A metal weapon caught on a guard. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	FDAFeedbackEffect GuardClang;

	/** Fists, staves, arrows or teeth caught on a guard. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	FDAFeedbackEffect GuardThud;

	/** A metal weapon parried. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	FDAFeedbackEffect ParryClang;

	/** Arrows, heavy misses and slams meeting the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Effects")
	FDAFeedbackEffect GroundDust;

	/**
	 * On = the effects above also play their own Sound. Off by default, because DarkAge Audio > Impacts already plays
	 * every blow by what it hits: with both on, metal and blunt blows are heard twice.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Sound")
	bool bImpactSounds = false;

	/** Impact sounds fade to nothing over this distance from the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Sound", meta = (ClampMin = "100.0", Units = "cm"))
	float SoundRange = 3000.f;

	/** Each impact's pitch varies by up to this much either way, so repeated hits don't sound the same. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Sound", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float PitchVariation = 0.08f;

	// ---- Per weapon: shake tier, weight, metal ----

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Weapons")
	FDAWeaponFeedback Unarmed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Weapons")
	FDAWeaponFeedback Dagger;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Weapons")
	FDAWeaponFeedback Sword;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Weapons")
	FDAWeaponFeedback Axe;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Weapons")
	FDAWeaponFeedback Spear;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Weapons")
	FDAWeaponFeedback Bow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Weapons")
	FDAWeaponFeedback Staff;

	/** Attacks with no weapon class: every enemy and animal. Animals and roots never count as metal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Weapons")
	FDAWeaponFeedback Other;

	// ---- Camera shake ----

	/** Strength of every shake. 0 = none. Players can also switch shake off for themselves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Camera Shake", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float ShakeIntensity = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Camera Shake")
	FDAShakeTierSettings LightShake = FDAShakeTierSettings(0.15f, 0.35f, 0.8f, 20.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Camera Shake")
	FDAShakeTierSettings MediumShake = FDAShakeTierSettings(0.25f, 0.8f, 2.f, 17.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Camera Shake")
	FDAShakeTierSettings HeavyShake = FDAShakeTierSettings(0.4f, 1.6f, 4.f, 14.f);

	/** Shake of a parry, whatever the weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Camera Shake")
	EDAShakeTier ParryShake = EDAShakeTier::Medium;

	/** Least shake of a hit that breaks a guard or posture, or finishes someone off. The weapon's own counts if it is stronger. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Camera Shake")
	EDAShakeTier BreakShake = EDAShakeTier::Heavy;

	/** Share of the shake a blocked hit keeps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Camera Shake", meta = (ClampMin = "0.0", UIMax = "1.0"))
	float BlockedShakeScale = 0.6f;

	/** Share of the shake felt by whoever is struck. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Camera Shake", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float TargetShakeScale = 1.f;

	/** Share felt by a melee attacker when the blow lands. Archers feel nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Camera Shake", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float AttackerShakeScale = 0.5f;

	/** Share felt by bystanders right beside the hit, fading to nothing at BystanderShakeRadius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Camera Shake", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float BystanderShakeScale = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Camera Shake", meta = (ClampMin = "0.0", Units = "cm"))
	float BystanderShakeRadius = 700.f;

	// ---- Hit stop ----

	/** Fighters freeze for a moment when a melee blow lands. Only the picture stops: movement, timing and damage go on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Hit Stop")
	bool bHitStop = true;

	/** Freeze of the lightest blow that lands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Hit Stop", meta = (EditCondition = "bHitStop", ClampMin = "0.0", ClampMax = "0.5", Units = "s"))
	float LightestHitStop = 0.06f;

	/** Freeze of the heaviest. Blows in between are placed by their weight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Hit Stop", meta = (EditCondition = "bHitStop", ClampMin = "0.0", ClampMax = "0.5", Units = "s"))
	float HeaviestHitStop = 0.12f;

	/** Freeze of a critical hit, whatever its weight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Hit Stop", meta = (EditCondition = "bHitStop", ClampMin = "0.0", ClampMax = "0.5", Units = "s"))
	float CriticalHitStop = 0.18f;

	/** How much of a blow's weight is the damage it did; the rest is the weapon's own weight. 0 = weapon only, 1 = damage only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Hit Stop", meta = (EditCondition = "bHitStop", ClampMin = "0.0", ClampMax = "1.0"))
	float DamageShareOfWeight = 0.5f;

	/** Damage worth this share of the target's full health weighs the most. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Hit Stop", meta = (EditCondition = "bHitStop", ClampMin = "0.01", ClampMax = "1.0"))
	float HeaviestDamageHealthShare = 0.25f;

	/** Multiplies every hit stop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Hit Stop", meta = (EditCondition = "bHitStop", ClampMin = "0.0", UIMax = "3.0"))
	float HitStopScale = 1.f;

	/** Hit stop of a parry, whatever the weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Hit Stop", meta = (EditCondition = "bHitStop", ClampMin = "0.0", ClampMax = "0.5", Units = "s"))
	float ParryHitStop = 0.08f;

	/** Longest a fighter stays frozen when several blows land together. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Hit Stop", meta = (EditCondition = "bHitStop", ClampMin = "0.0", ClampMax = "1.0", Units = "s"))
	float MaxHitStop = 0.18f;

	/** Animation speed while frozen. 0 = a dead stop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Hit Stop", meta = (EditCondition = "bHitStop", ClampMin = "0.0", ClampMax = "1.0"))
	float HitStopAnimationSpeed = 0.05f;

	/** A player only sees hit stop in fights of their own. Off = in every fight they can see. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Hit Stop", meta = (EditCondition = "bHitStop"))
	bool bHitStopOnlyOwnFights = true;

	// ---- Damage numbers ----

	/** Off = nobody sees damage numbers. On = each player can still switch them off in Settings > Interface. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers")
	bool bDamageNumbers = true;

	/** Who sees a hit's number. The server sends it to nobody else. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers"))
	EDADamageNumberAudience NumberAudience = EDADamageNumberAudience::AttackerAndTarget;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers", ClampMin = "6", UIMax = "60"))
	int32 NumberFontSize = 20;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers", ClampMin = "0.1", UIMax = "4.0", Units = "s"))
	float NumberSeconds = 0.9f;

	/** How far a number travels in its life. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers", ClampMin = "0.0", UIMax = "300.0", Units = "cm"))
	float NumberTravel = 70.f;

	/** Most numbers on screen at once; the oldest goes first. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers", ClampMin = "1", UIMax = "100"))
	int32 MaxNumbers = 30;

	/** Colour, size and motion per damage type, one row each. A type with no row, or no table at all, uses the styles below. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers", RequiredAssetDataTags = "RowStructure=/Script/DAGameplay.DADamageNumberRow"))
	TSoftObjectPtr<UDataTable> DamageNumberTable;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers"))
	FDADamageNumberStyle SlashNumber = FDADamageNumberStyle(FLinearColor(1.f, 0.9f, 0.75f), EDADamageNumberMotion::Arc);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers"))
	FDADamageNumberStyle PierceNumber = FDADamageNumberStyle(FLinearColor(0.95f, 0.8f, 0.3f), EDADamageNumberMotion::Rise);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers"))
	FDADamageNumberStyle BluntNumber = FDADamageNumberStyle(FLinearColor(0.8f, 0.55f, 0.35f), EDADamageNumberMotion::Arc, 1.1f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers"))
	FDADamageNumberStyle ArcaneNumber = FDADamageNumberStyle(FLinearColor(0.6f, 0.5f, 1.f), EDADamageNumberMotion::Rise);

	/** Hits with no damage type: every enemy and animal attack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers"))
	FDADamageNumberStyle OtherNumber = FDADamageNumberStyle(FLinearColor(0.9f, 0.9f, 0.9f), EDADamageNumberMotion::Rise);

	/** Damage the player takes is shown in TakenColour, whatever its type. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers"))
	bool bRecolourDamageTaken = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers && bRecolourDamageTaken"))
	FLinearColor TakenColour = FLinearColor(1.f, 0.18f, 0.12f);

	/** Critical hits the player deals are shown in CriticalColour, whatever their type. Off = they keep their type's colour and stand out by size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers"))
	bool bRecolourCriticals = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers && bRecolourCriticals"))
	FLinearColor CriticalColour = FLinearColor(1.f, 0.55f, 0.05f);

	/** How fast a critical's number grows with its damage multiplier. 1 = a x1.5 critical is 1.5 times as big; 0 = always the least size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers", ClampMin = "0.0", UIMax = "3.0"))
	float CriticalSizeGrowth = 1.f;

	/** Least and most a critical's number is enlarged. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers", ClampMin = "0.1", UIMax = "5.0"))
	float MinCriticalSizeScale = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback|Damage Numbers", meta = (EditCondition = "bDamageNumbers", ClampMin = "0.1", UIMax = "5.0"))
	float MaxCriticalSizeScale = 2.5f;

	const FDAFeedbackEffect& GetEffect(EDAFeedbackEffect Which) const;
	/** Null for None. */
	const FDAShakeTierSettings* GetShake(EDAShakeTier Tier) const;
	const FDAWeaponFeedback& GetWeapon(const TOptional<EDAWeaponKind>& Kind) const;
	/** From DamageNumberTable if it is loaded and has the type's row, otherwise from the styles above. */
	FDADamageNumberStyle GetNumberStyle(const TOptional<EDADamageType>& Type) const;
};

/** Hit feedback as an asset, so it can be tuned in the editor and swapped whole. Named in Project Settings > DarkAge Combat. */
UCLASS(BlueprintType)
class DAGAMEPLAY_API UDACombatFeedbackDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Feedback", meta = (ShowOnlyInnerProperties))
	FDACombatFeedbackSettings Settings;
};

/** One hit as the server describes it to a player near enough to see it. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAHitFeedback
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	EDAHitFeedbackKind Kind = EDAHitFeedbackKind::Hit;

	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	FVector_NetQuantize Location;

	/** Away from what was struck. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	FVector_NetQuantizeNormal Normal = FVector_NetQuantizeNormal(FVector::UpVector);

	/** Either may be null on a client that doesn't have the actor. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	TObjectPtr<AActor> Attacker = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	TObjectPtr<AActor> Target = nullptr;

	/** Only means something with bHasWeapon; enemies and animals have no weapon class. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	EDAWeaponKind Weapon = EDAWeaponKind::Unarmed;

	/** Only means something with bHasDamageType. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	EDADamageType DamageType = EDADamageType::Blunt;

	/** What the target is made of. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	EDABodySurface Surface = EDABodySurface::Flesh;

	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	bool bHasWeapon = false;

	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	bool bHasDamageType = false;

	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	bool bHeavy = false;

	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	bool bMelee = true;

	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	bool bCritical = false;

	/** What the critical multiplied the damage by, before armour. 1 if it wasn't one. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	float CriticalMultiplier = 1.f;

	/** Damage dealt as a percentage of the target's full health, up to 100. Sent only to players who see this hit's hit stop. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	uint8 HealthPercent = 0;

	/** The weapon rings on a guard. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	bool bMetal = false;

	/** The target wears mail or plate. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	bool bMetalArmour = false;

	/** Damage dealt after armour and everything else. 0 = none, or this player isn't meant to see it. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit Feedback")
	int32 Damage = 0;

	TOptional<EDAWeaponKind> GetWeapon() const { return bHasWeapon ? TOptional<EDAWeaponKind>(Weapon) : TOptional<EDAWeaponKind>(); }
	TOptional<EDADamageType> GetDamageType() const { return bHasDamageType ? TOptional<EDADamageType>(DamageType) : TOptional<EDADamageType>(); }
};

/** What to play for a hit, as pure functions, so it can be tested without a world. */
struct DAGAMEPLAY_API FDACombatFeedbackRules
{
	using FEffectList = TArray<EDAFeedbackEffect, TInlineAllocator<3>>;

	static FEffectList SelectEffects(const FDAHitFeedback& Hit, const FDACombatFeedbackSettings& Settings);

	/** Size of Which for this hit, all multipliers in. */
	static float EffectScale(EDAFeedbackEffect Which, const FDAHitFeedback& Hit, const FDACombatFeedbackSettings& Settings);

	static EDAShakeTier SelectShake(const FDAHitFeedback& Hit, const FDACombatFeedbackSettings& Settings);

	/** Share of the shake one player feels. Distance: from them to the hit. */
	static float ShakeScale(const FDAHitFeedback& Hit, bool bIsTarget, bool bIsAttacker, float Distance, const FDACombatFeedbackSettings& Settings);

	/** How strong a shake still is at Elapsed seconds: its StrengthOverTime. 0 once its Duration is over. */
	static float ShakeStrength(float Elapsed, const FDAShakeTierSettings& Tier);

	/** Offset of a shake at Elapsed seconds, from -1 to 1 on each axis times ShakeStrength. */
	static FVector ShakeOffset(float Elapsed, const FDAShakeTierSettings& Tier);

	/** How weighty a blow was, 0 to 1: part the weapon, part the damage done. */
	static float BlowWeight(const FDAHitFeedback& Hit, const FDACombatFeedbackSettings& Settings);

	/** Seconds both fighters freeze. 0 for anything but a melee blow that met someone. */
	static float HitStopSeconds(const FDAHitFeedback& Hit, const FDACombatFeedbackSettings& Settings);

	/** When a fighter frozen since Start, until End, thaws after another blow at Now. Never later than MaxHitStop after Start. */
	static double ExtendHitStop(double Start, double End, double Now, float Seconds, float MaxSeconds);

	/** How much a critical that multiplied its damage by Multiplier enlarges the number. */
	static float CriticalSize(float Multiplier, const FDACombatFeedbackSettings& Settings);

	/** bTaken: the player looking at it is the one who was hit. */
	static FDADamageNumberStyle NumberStyle(const FDAHitFeedback& Hit, bool bTaken, const FDACombatFeedbackSettings& Settings);

	/** Where a number is at Alpha (0..1) of its life: X across the screen and Y up, as shares of NumberTravel. Side: -1 or 1. */
	static FVector2D NumberOffset(EDADamageNumberMotion Motion, float Alpha, float Side);
	static float NumberOpacity(float Alpha);

	/** Whether this player is sent the hit's number. */
	static bool SeesNumber(bool bIsTarget, bool bIsAttacker, const FDACombatFeedbackSettings& Settings);

	/** Where on the target a blow from Origin landed: the traced point if it is usable, otherwise the near side of the body. */
	static FVector ImpactPoint(const FVector& TargetLocation, float TargetRadius, const FVector& Origin, bool bOnGuard, const FHitResult* Traced);
};

/** Server: tells every player near enough about a hit. Does nothing on clients. */
struct DAGAMEPLAY_API FDACombatFeedback
{
	/** Called by FDACombatHits::ServerApply for every hit; don't call it for a hit that went through there. */
	static void ServerSendHit(const UAbilitySystemComponent& SourceASC, const UAbilitySystemComponent& TargetASC,
		const FDACombatHit& Hit, EDACombatHitOutcome Outcome, float Damage, bool bCritical, float CriticalMultiplier);

	/** A blow met the world at Location instead of a body. Weapon unset = no weapon class. */
	static void ServerSendGround(AActor* Attacker, const FVector& Location, const FVector& Normal,
		const TOptional<EDAWeaponKind>& Weapon, bool bHeavy, bool bMelee);

	/** Same, on the ground under Point. Nothing if there is none within a few metres. */
	static void ServerSendGroundBelow(AActor* Attacker, const FVector& Point, const TOptional<EDAWeaponKind>& Weapon, bool bHeavy, bool bMelee);

	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnServerFeedback, const UWorld* /*World*/, const FDAHitFeedback&);
	/** Server: every piece of feedback, with its real damage, before it is sent. */
	static FOnServerFeedback OnServerFeedback;

private:
	static void Send(UWorld& World, const FDAHitFeedback& Feedback);
};
