// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayModMagnitudeCalculation.h"
#include "DAMMC_StaminaCost.generated.h"

class UGameplayAbility;

/**
 * Magnitude for UDAGE_StaminaCost: minus the StaminaCost of the ability that owns the spec.
 * One cost effect serves every ability; each ability sets its own cost as a Blueprint default.
 * GAS CheckCost evaluates this too, so an ability fails to activate when Stamina is too low.
 */
UCLASS()
class DAGAMEPLAY_API UDAMMC_StaminaCost : public UGameplayModMagnitudeCalculation
{
	GENERATED_BODY()

public:
	virtual float CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const override;

	/** Stamina cost of Ability (0 if it is not a DA ability). Exposed for tests. */
	static float GetStaminaCostOf(const UGameplayAbility* Ability);
};
