// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Abilities/DAGameplayAbility.h"
#include "DAGameplayTags.h"

UDAGameplayAbility::UDAGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	NetSecurityPolicy = EGameplayAbilityNetSecurityPolicy::ClientOrServer;
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Dead);
}
