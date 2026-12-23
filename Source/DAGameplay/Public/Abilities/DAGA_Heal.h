// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/DAGameplayAbility.h"
#include "DAGA_Heal.generated.h"

class UDACombatTuningDataAsset;

/**
 * Out-of-combat bandage/remedy heal-over-time ability (Stage 1 Combat System).
 * Applies State.Healing and ticks HP recovery on the server until duration completes,
 * MaxHealth is reached, or combat interrupts it.
 */
UCLASS()
class DAGAMEPLAY_API UDAGA_Heal : public UDAGameplayAbility
{
	GENERATED_BODY()

public:
	UDAGA_Heal();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Healing")
	TObjectPtr<UDACombatTuningDataAsset> CombatTuning;

private:
	void OnHealTick();

	/** Server: what this bandage will heal in all, by the player's d20 on Herbalism (FDAWorldDiceRules, Bandaging). */
	float RollTotalHeal(float BaseHeal);

	FTimerHandle HealTickTimer;
	float RemainingDuration = 0.f;
	float LastObservedHealth = 0.f;
	/** The last roll's healing, kept for BandageRollSeconds so stopping early can't buy a new roll. */
	float TotalHeal = 0.f;
	double LastRollTime = -1.0e9;
};
