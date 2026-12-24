// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DADamageBreakdown.h"
#include "Engine/HitResult.h"
#include "Items/DAWeaponTypes.h"
#include "Templates/SubclassOf.h"

class UAbilitySystemComponent;
class UDACombatTuningDataAsset;
class UGameplayEffect;

/** What came of one hit. */
enum class EDACombatHitOutcome : uint8
{
	/** Nothing to hit: dead, or downed and not being executed. */
	NoTarget,
	/** Dodge i-frames, or a partymate the party rules protect. */
	Avoided,
	/** Turned aside. No damage; a melee attacker loses posture, staggers and is open to a riposte. */
	Parried,
	/** Caught on the guard: reduced damage, and the defender paid stamina and posture. */
	Blocked,
	/** Their stamina or shield gave out under it: the guard is down and they reel briefly. Posture held. */
	GuardBroken,
	/** The hit broke the defender's posture, through a guard or without one. */
	PostureBroken,
	/** Landed clean. */
	Hit,
	/** Finished off a downed target. */
	Executed,
};

/** One hit about to land, whoever throws it. */
struct DAGAMEPLAY_API FDACombatHit
{
	/** Damage before the guard, crits, armour and damage reduction. */
	float Damage = 0.f;
	/** Unset = no damage type, so armour and resistances change nothing. */
	TOptional<EDADamageType> DamageType;
	/** What struck, which decides how fast it wears down a shield. Unset = no weapon class (enemies, animals). */
	TOptional<EDAWeaponKind> WeaponKind;
	bool bHeavy = false;
	/** Melee attackers lose posture and stagger when parried, and only melee hits can riposte. An archer across the field does not. */
	bool bMelee = true;
	/** Finishes off a downed target instead of passing over it. Players' heavy swings only; enemies leave the downed alone. */
	bool bCanExecute = false;
	/** Where the blow comes from: decides whether the defender's guard faces it. */
	FVector Origin = FVector::ZeroVector;
	/** Physical hit, when a trace or sweep found one. */
	TOptional<FHitResult> HitResult;
	const UObject* SourceObject = nullptr;
	/** For the death replay: who struck and with what move ("Barrow Knight", "Cleave"). Empty = a player and their weapon. */
	FText AttackerName;
	FText AttackName;
	float Level = 1.f;
	/** A second type dealt by the same blow, and its share of the damage (0 = none). Needs DamageType. */
	EDADamageType MinorDamageType = EDADamageType::Pierce;
	float MinorDamageShare = 0.f;
	/** Defaults to UDAGE_Damage. */
	TSubclassOf<UGameplayEffect> DamageEffect;
	/** Tuning of the attacking class, if it has its own. */
	const UDACombatTuningDataAsset* Tuning = nullptr;
};

/**
 * The one place a hit lands. Player swings, arrows and enemy attacks all call ServerApply, so dodging, parrying,
 * blocking and posture work the same against everything. Server only.
 */
struct DAGAMEPLAY_API FDACombatHits
{
	static EDACombatHitOutcome ServerApply(UAbilitySystemComponent& SourceASC, UAbilitySystemComponent& TargetASC, const FDACombatHit& Hit);

	/** True if the blow reached the target's body or guard. An execution doesn't count: the helpless teach no skill. */
	static bool Landed(EDACombatHitOutcome Outcome);

	/** Server: a landed hit trains the wielder's weapon skill. Wielder may be the pawn or its player state. */
	static void ServerTrainWeaponSkill(const AActor* Wielder, const AActor* Target, FName Activity);

private:
	/** What got through to the target and why, for the feedback and the death replay. */
	struct FDealt
	{
		float Damage = 0.f;
		bool bCritical = false;
		float CriticalMultiplier = 1.f;
		FDADamageBreakdown Maths;
	};
	static EDACombatHitOutcome Resolve(UAbilitySystemComponent& SourceASC, UAbilitySystemComponent& TargetASC, const FDACombatHit& Hit, FDealt& OutDealt);
};
