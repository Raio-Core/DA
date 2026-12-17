// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/DAGameplayAbility.h"
#include "DAGA_Dodge.generated.h"

class UAnimMontage;

/**
 * Dodge: a short predicted dash with an invulnerability window, paid for with stamina.
 * Movement uses a GAS root motion source, so the character movement component predicts it on the
 * owning client and corrects it from the server. I-frames are the State.Invulnerable tag; only the
 * server's copy decides damage (see UDAExecCalc_Damage).
 * Cancels an in-progress light melee swing (dodge-cancel) by default.
 */
UCLASS()
class DAGAMEPLAY_API UDAGA_Dodge : public UDAGameplayAbility
{
	GENERATED_BODY()

public:
	UDAGA_Dodge();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/**
	 * Horizontal unit direction for a dodge: along the movement input (acceleration) if there is any,
	 * otherwise straight back from Forward. Pure, so it is testable without a world.
	 */
	static FVector ResolveDodgeDirection(const FVector& Acceleration, const FVector& Forward);

protected:
	/** Distance covered by the dash, in cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Dodge", meta = (ClampMin = "0", UIMin = "0"))
	float Distance = 500.f;

	/** Seconds the dash lasts; the ability ends (and can be used again) after this. */
	UPROPERTY(EditDefaultsOnly, Category = "Dodge", meta = (ClampMin = "0.05", UIMin = "0.05"))
	float Duration = 0.35f;

	/** Seconds from activation until the i-frames start. */
	UPROPERTY(EditDefaultsOnly, Category = "Dodge|Invulnerability", meta = (ClampMin = "0", UIMin = "0"))
	float InvulnerabilityStart = 0.f;

	/** Length of the i-frame window. Always ends when the dodge ends. */
	UPROPERTY(EditDefaultsOnly, Category = "Dodge|Invulnerability", meta = (ClampMin = "0", UIMin = "0"))
	float InvulnerabilityDuration = 0.3f;

	/** Speed the character keeps when the dash ends, in cm/s. */
	UPROPERTY(EditDefaultsOnly, Category = "Dodge", meta = (ClampMin = "0", UIMin = "0"))
	float ExitSpeed = 300.f;

	UPROPERTY(EditDefaultsOnly, Category = "Dodge")
	bool bAllowInAir = false;

	/**
	 * Animation hook. Optional; leave empty until a dodge animation exists. Use an in-place montage
	 * (no root motion): the dash itself is driven by the root motion source above.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Dodge")
	TSoftObjectPtr<UAnimMontage> Montage;

private:
	UFUNCTION()
	void OnInvulnerabilityStart();

	UFUNCTION()
	void OnInvulnerabilityEnd();

	UFUNCTION()
	void OnDodgeFinished();

	void SetInvulnerable(bool bInvulnerable);

	bool bInvulnerableApplied = false;
};
