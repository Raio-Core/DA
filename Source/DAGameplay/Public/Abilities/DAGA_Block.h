// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/DAGameplayAbility.h"
#include "DAGA_Block.generated.h"

class UDACombatTuningDataAsset;

/**
 * Block & Timed Parry ability (Stage 1.1 Combat System).
 * Raising guard grants State.Blocking + State.Stamina.RegenBlocked until input release,
 * and opens State.Parrying for ParryWindowSeconds (0.22s default, tunable via UDACombatTuningDataAsset).
 */
UCLASS()
class DAGAMEPLAY_API UDAGA_Block : public UDAGameplayAbility
{
	GENERATED_BODY()

public:
	UDAGA_Block();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	float ResolveParryWindowSeconds() const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Block")
	TObjectPtr<UDACombatTuningDataAsset> CombatTuning;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Block", meta = (ClampMin = "0.05", Units = "s"))
	float DefaultParryWindowSeconds = 0.22f;

private:
	UFUNCTION()
	void OnParryWindowExpired();

	void SetParryingTag(bool bActive);

	bool bParryingApplied = false;
	FTimerHandle ParryTimerHandle;
};
