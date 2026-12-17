// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Effects/DAMMC_StaminaCost.h"
#include "Abilities/DAGameplayAbility.h"
#include "GameplayEffect.h"

float UDAMMC_StaminaCost::GetStaminaCostOf(const UGameplayAbility* Ability)
{
	const UDAGameplayAbility* DAAbility = Cast<UDAGameplayAbility>(Ability);
	return DAAbility ? FMath::Max(DAAbility->GetStaminaCost(), 0.f) : 0.f;
}

float UDAMMC_StaminaCost::CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const
{
	const FGameplayEffectContextHandle& Context = Spec.GetContext();
	const UGameplayAbility* Ability = Context.GetAbilityInstance_NotReplicated();
	if (!Ability)
	{
		Ability = Context.GetAbility();
	}
	return -GetStaminaCostOf(Ability);
}
