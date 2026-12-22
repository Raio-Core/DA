// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "DAAbilitySystemComponent.generated.h"

class UGameplayAbility;
class UGameplayEffect;
struct FOnAttributeChangeData;

UCLASS()
class DAGAMEPLAY_API UDAAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	/** Server only. Grants abilities once; DA abilities are keyed by their InputTag. */
	void GrantAbilities(const TArray<TSubclassOf<UGameplayAbility>>& Abilities);

	/** Server only. Applies an instant effect that sets starting attribute values. */
	void ApplyDefaultAttributes(TSubclassOf<UGameplayEffect> AttributeEffect);

	/** Client or server: activate (or forward input to) abilities whose input tag matches. */
	void AbilityInputPressed(const FGameplayTag& InputTag);
	void AbilityInputReleased(const FGameplayTag& InputTag);

	bool HasGrantedStartupAbilities() const { return bStartupAbilitiesGranted; }

	/**
	 * Server only. Starts stamina regen (safe to call on every spawn).
	 * Rate and delay come from the StaminaRegenRate / StaminaRegenDelay attributes; any drop in Stamina
	 * (ability costs, blocking, a lower MaxStamina) restarts the delay. Paused while State.Dead or
	 * State.Stamina.RegenBlocked is present.
	 */
	/**
	 * Server only. Removes up to Amount from Stamina (never below 0) and restarts the regen delay, like any other spend.
	 * Returns true only if the whole Amount was available. Used for costs that aren't abilities: jumping, sprinting.
	 */
	bool SpendStamina(float Amount);

	void StartStaminaRegen();
	void StopStaminaRegen();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	/** Seconds between server regen steps. Lower is smoother but replicates Stamina more often. */
	UPROPERTY(EditDefaultsOnly, Category = "Stamina", meta = (ClampMin = "0.02", UIMin = "0.05", UIMax = "0.5"))
	float StaminaRegenInterval = 0.1f;

	/** Optional combat tuning asset for posture regeneration rate and delay. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	TObjectPtr<class UDACombatTuningDataAsset> CombatTuning;

private:
	void TickStaminaRegen();
	void OnStaminaChanged(const FOnAttributeChangeData& Data);
	void OnPostureChanged(const FOnAttributeChangeData& Data);

	bool bStartupAbilitiesGranted = false;

	FTimerHandle StaminaRegenTimer;
	FDelegateHandle StaminaChangedHandle;
	FDelegateHandle PostureChangedHandle;
	double LastStaminaSpendTime = -1.0e9;
	double LastPostureDamageTime = -1.0e9;
	double LastStaminaRegenTime = 0.0;
	bool bApplyingStaminaRegen = false;
	bool bApplyingPostureRegen = false;
};
