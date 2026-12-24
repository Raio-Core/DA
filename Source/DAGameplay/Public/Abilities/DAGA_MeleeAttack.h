// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/DAGameplayAbility.h"
#include "Items/DAWeaponTypes.h"
#include "DAGA_MeleeAttack.generated.h"

class UAnimMontage;
class UDACombatTuningDataAsset;
class UGameplayEffect;

/**
 * Server-authoritative weapon attack: a melee swing, or a shot for ranged weapons (bow).
 * The owning client predicts activation and the montage; only the server sweeps or traces for hits and applies damage.
 *
 * The wielded main-hand weapon (UDAEquipmentComponent::GetWieldedWeaponItem) decides reach, timing, stamina cost and
 * damage type, read from the server's own item catalog. With no weapon the defaults below are the unarmed attack.
 * Ranged weapons take their ammo from the wielder's inventory on the server; no ammo, no shot.
 */
UCLASS()
class DAGAMEPLAY_API UDAGA_MeleeAttack : public UDAGameplayAbility
{
	GENERATED_BODY()

public:
	UDAGA_MeleeAttack();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** The numbers of the swing in progress, or of the last one. */
	const FDAWeaponStats& GetActiveWeapon() const { return ActiveWeapon; }
	bool IsHeavyAttack() const { return bHeavyAttack; }

protected:
	/** Cosmetic swing. Plays through the ASC so simulated proxies see it too. */
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	TSoftObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	TSubclassOf<UGameplayEffect> DamageEffect;

	/** Unarmed damage (a weapon replaces this). */
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	float BaseDamage = 20.f;

	/** Seconds from activation to the hit sweep. */
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	float HitDelay = 0.35f;

	/** Seconds from activation until the ability ends (and can be used again). */
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	float SwingDuration = 0.8f;

	/** Reach in front of the capsule, in cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	float Range = 150.f;

	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	float Radius = 60.f;

	/** When true, ActivateAbility scales damage, stamina cost, and timing via FDACombatRules::ComputeHeavyStats. */
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	bool bHeavyAttack = false;

	/** Combat numbers for this attack only. Empty = Project Settings > DarkAge Combat. */
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	TObjectPtr<UDACombatTuningDataAsset> CombatTuning;

	/** The stats this activation fights with: the wielded weapon's, or the unarmed defaults above. */
	FDAWeaponStats ResolveWeapon() const;

private:
	UFUNCTION()
	void OnHitFrame();

	UFUNCTION()
	void OnSwingFinished();

	void ServerSweepAndApplyDamage();
	void ServerShootAndApplyDamage();

	/** Server: one hit of ActiveWeapon's damage, tagged with its damage type. */
	bool ApplyHit(class UAbilitySystemComponent& SourceASC, class UAbilitySystemComponent& TargetASC, const FHitResult& Hit);

	/** Server: the same damage against a wall. Only a Keep under siege minds. */
	void ApplyToWall(AActor* Wall) const;

	/** The active weapon's damage scaled by the wielder's skill with it. */
	float GetSkilledDamage() const;

	/** Resolved at activation; the hit frame uses the same numbers even if gear changes mid-swing. */
	FDAWeaponStats ActiveWeapon;
};

/**
 * Heavy melee attack variant: binds to Input.Melee.Heavy / Ability.Melee.Heavy
 * and enables bHeavyAttack scaling on top of UDAGA_MeleeAttack.
 */
UCLASS()
class DAGAMEPLAY_API UDAGA_HeavyAttack : public UDAGA_MeleeAttack
{
	GENERATED_BODY()

public:
	UDAGA_HeavyAttack();
};
