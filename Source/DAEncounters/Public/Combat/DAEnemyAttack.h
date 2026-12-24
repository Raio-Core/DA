// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DAAttackShape.h"
#include "Items/DAWeaponTypes.h"
#include "DAEnemyAttack.generated.h"

class UAnimMontage;

/**
 * One telegraphed attack an enemy can use. The timeline is fixed and server-owned:
 *   telegraph starts -> WindupSeconds -> damage lands on whoever is inside the shape right then -> RecoverSeconds.
 *
 * Fairness rule: WindupSeconds must be at least FDAEnemyAttack::MinWindupSeconds. A player needs time to see the telegraph,
 * react and start a dodge, and the dodge i-frames (State.Invulnerable) only protect them if they cover the moment the
 * damage lands. The data validation of enemy definitions rejects shorter windups.
 */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDAEnemyAttack
{
	GENERATED_BODY()

	/** Shortest windup a definition may use, in seconds. Reaction time plus the dodge's start-up. */
	static constexpr float MinWindupSeconds = 0.6f;

	/** For logs and the telegraph event ("Cleave", "Ground Slam"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	FDAAttackShape Shape;

	/** Base damage before the target's reduction. Lands through FDACombatHits, so players can dodge, block or parry it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0.0"))
	float Damage = 15.f;

	/** What kind of harm it does, against the target's armour and resistances. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	EDADamageType DamageType = EDADamageType::Blunt;

	/** A second type dealt by the same blow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (EditCondition = "MinorDamageShare > 0"))
	EDADamageType MinorDamageType = EDADamageType::Pierce;

	/** Share of the damage dealt as the minor type. 0 = no minor type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float MinorDamageShare = 0.f;

	/** A slam or a charge: wears down a guard as fast as a player's heavy attack does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	bool bHeavy = false;

	/** Seconds from the start of the telegraph to the damage. The shape does not follow the target during this time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0.6", Units = "s"))
	float WindupSeconds = 0.9f;

	/** Seconds the enemy is committed after the damage before it can act again. A window for the player to hit back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0.0", Units = "s"))
	float RecoverSeconds = 0.8f;

	/** Seconds before this attack can be chosen again, counted from the start of the telegraph. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0.0", Units = "s"))
	float CooldownSeconds = 2.f;

	/** The enemy starts this attack only when its target is at least this far away, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0.0", Units = "cm"))
	float MinTargetDistance = 0.f;

	/** The enemy starts this attack only when its target is no further than this, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "10.0", Units = "cm"))
	float MaxTargetDistance = 220.f;

	/** Relative chance when several attacks are possible. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "1"))
	int32 Weight = 1;

	/** Cosmetic. Assign a montage from the purchased animation packs. Plays on every client; it never decides damage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack|Cosmetic")
	TSoftObjectPtr<UAnimMontage> Montage;

	/** Empty if the attack is usable, otherwise why not. */
	FString Validate() const;

	/** Total committed time: windup plus recovery. */
	float GetDurationSeconds() const { return WindupSeconds + RecoverSeconds; }
};
