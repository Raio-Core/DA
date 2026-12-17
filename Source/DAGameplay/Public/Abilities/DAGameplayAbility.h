// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "DAGameplayAbility.generated.h"

/** Base for DarkAge abilities: predicted locally, executed and validated on the server. */
UCLASS(Abstract)
class DAGAMEPLAY_API UDAGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UDAGameplayAbility();

	/** Input tag that activates this ability (see DAGameplayTags::Input_*). */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	FGameplayTag InputTag;

	float GetStaminaCost() const { return StaminaCost; }

	/** No cost effect when the shared stamina cost is in use and StaminaCost is 0. */
	virtual UGameplayEffect* GetCostGameplayEffect() const override;

protected:
	/**
	 * Stamina paid on commit through UDAGE_StaminaCost. Activation fails (nothing is spent) when the
	 * owner has less than this. Tune per ability in Blueprint defaults.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Costs", meta = (ClampMin = "0", UIMin = "0"))
	float StaminaCost = 0.f;
};
