// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "DAAbilitySystemComponent.generated.h"

class UGameplayAbility;
class UGameplayEffect;
struct FOnAttributeChangeData;

/** Server: someone finished this downed character off. */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnExecuted, AActor* /*Executor*/);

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

	/**
	 * Owning client: if this input was pressed while its ability could not start (mid-swing, mid-dodge) and is still
	 * held, try again now. Lets a guard raised a moment too early come up as soon as the swing ends.
	 */
	void RetryRefusedInput(const FGameplayTag& InputTag);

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

	/** Server only. Takes posture away; at zero it breaks (UDAAttributeSet::OnPostureBroken). Ignored while already broken. */
	void ServerDamagePosture(float Amount, AActor* PostureInstigator);

	/** Server only. Breaks posture outright, whatever is left of it. Ignored while already broken or if it has none. */
	void ServerBreakPosture(AActor* PostureInstigator);

	/** Server only. One step of posture recovery. The stamina timer calls it; owners without that timer (enemies) call it themselves. */
	void StepPostureRegen(float DeltaSeconds);

	/** Server only. Fired by FDACombatHits when an execution lands; the owner's character does the dying. */
	FDAOnExecuted OnExecuted;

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

	bool bStartupAbilitiesGranted = false;

	/** Inputs held down whose ability refused to start. See RetryRefusedInput. */
	FGameplayTagContainer RefusedInputs;

	FTimerHandle StaminaRegenTimer;
	FDelegateHandle StaminaChangedHandle;
	double LastStaminaSpendTime = -1.0e9;
	double LastPostureDamageTime = -1.0e9;
	double LastStaminaRegenTime = 0.0;
	bool bApplyingStaminaRegen = false;
};
