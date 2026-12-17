// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Abilities/DAGameplayAbility.h"
#include "DAGameplayTags.h"
#include "Effects/DAGameplayEffects.h"

UDAGameplayAbility::UDAGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	NetSecurityPolicy = EGameplayAbilityNetSecurityPolicy::ClientOrServer;
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Dead);
	CostGameplayEffectClass = UDAGE_StaminaCost::StaticClass();
}

UGameplayEffect* UDAGameplayAbility::GetCostGameplayEffect() const
{
	if (StaminaCost <= 0.f && CostGameplayEffectClass == UDAGE_StaminaCost::StaticClass())
	{
		return nullptr;
	}
	return Super::GetCostGameplayEffect();
}
