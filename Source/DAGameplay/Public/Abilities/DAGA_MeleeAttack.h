// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/DAGameplayAbility.h"
#include "DAGA_MeleeAttack.generated.h"

class UAnimMontage;
class UGameplayEffect;

/**
 * Server-authoritative melee swing.
 * The owning client predicts activation and the montage; only the server sweeps for hits and applies damage.
 */
UCLASS()
class DAGAMEPLAY_API UDAGA_MeleeAttack : public UDAGameplayAbility
{
	GENERATED_BODY()

public:
	UDAGA_MeleeAttack();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Cosmetic swing. Plays through the ASC so simulated proxies see it too. */
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	TSoftObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	TSubclassOf<UGameplayEffect> DamageEffect;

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

private:
	UFUNCTION()
	void OnHitFrame();

	UFUNCTION()
	void OnSwingFinished();

	void ServerSweepAndApplyDamage();
};
