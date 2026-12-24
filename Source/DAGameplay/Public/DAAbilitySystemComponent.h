// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DADamageTypes.h"
#include "AbilitySystemComponent.h"
#include "Items/DAWeaponTypes.h"
#include "DAAbilitySystemComponent.generated.h"

class UDAGA_Dodge;
class UGameplayAbility;
class UGameplayEffect;
struct FDACombatTuningSettings;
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

	/**
	 * Server only. This fighter's melee attack was parried: opens the riposte window for Parrier, sets State.Staggered and
	 * the State.Lockout.* tags the tuning asks for, and cuts short any ability those lock. The owner's character listens to
	 * State.Staggered for the rest. A broken posture is the harder stun, so it takes the stagger's place.
	 */
	void ServerStaggerFromParry(const FDACombatTuningSettings& Tuning, AActor* Parrier);

	/**
	 * Server only. This fighter's guard gave way: drops it, sets State.GuardBroken and the lockouts the tuning asks for.
	 * A broken posture is the harder stun, so nothing is added to one.
	 */
	void ServerBreakGuard(const FDACombatTuningSettings& Tuning);

	/** Server only. One step of what holding a guard up costs. The stamina timer calls it; does nothing with the guard down. */
	void StepGuardDrain(float DeltaSeconds);

	/** Server only. Ends either stagger (parried, guard broken) early and closes the riposte window: death, being downed, a fresh spawn. */
	void ServerClearStagger();

	/** Server only. True if a melee hit from Attacker is a riposte right now. */
	bool IsOpenToRiposte(const AActor* Attacker, bool bOnlyByParrier) const;
	void ServerCloseRiposte();

	/** Server only. What this fighter resists, worked out from worn gear or the enemy definition. Not replicated. */
	void SetDamageResistances(const FDADamageResistances& NewResistances) { DamageResistances = NewResistances; }
	/** Unset until gear or a definition sets it; the damage effect then goes by the Armour.Class.* tag. */
	const TOptional<FDADamageResistances>& GetDamageResistances() const { return DamageResistances; }

	/** Multiplies how long parries stagger this fighter and leave it open to a riposte. 0 = neither happens. */
	void SetParryStaggerScale(float NewScale) { ParryStaggerScale = FMath::Max(0.f, NewScale); }

	/** Server only. What this fighter is made of; hit effects are chosen from it. */
	void SetBodySurface(EDABodySurface NewSurface) { BodySurface = NewSurface; }
	EDABodySurface GetBodySurface() const { return BodySurface; }

	/** Server only. Fired by FDACombatHits when an execution lands; the owner's character does the dying. */
	FDAOnExecuted OnExecuted;

	/** Seconds until this fighter can dodge again. Meant for the owning client's HUD and the server; 0 anywhere else. */
	float GetDodgeCooldownRemaining() const;

	/** Cosmetic: lets everyone but the dodger, who predicted it, hear a dodge. DodgeClass says which tuning it uses. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastDodged(TSubclassOf<UDAGA_Dodge> DodgeClass);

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
	/** Which abilities a stagger holds back, one switch per State.Lockout.* tag. */
	struct FLockouts
	{
		bool bAttack = false;
		bool bGuard = false;
		bool bDodge = false;
		bool bHeal = false;
	};
	/** Sets StateTag and the lockouts for Seconds, cutting short what they lock. One stagger at a time: the newer replaces the older. */
	void StartStagger(const FGameplayTag& StateTag, float Seconds, const FLockouts& Lockouts);
	void EndStagger();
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

	float ParryStaggerScale = 1.f;
	EDABodySurface BodySurface = EDABodySurface::Flesh;
	FTimerHandle StaggerTimer;
	double RiposteOpenUntil = -1.0e9;
	TWeakObjectPtr<AActor> RiposteOwner;

	TOptional<FDADamageResistances> DamageResistances;
};
