// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Abilities/DAGA_Block.h"
#include "AbilitySystemComponent.h"
#include "Combat/DACombatTuning.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "Engine/World.h"
#include "TimerManager.h"

UDAGA_Block::UDAGA_Block()
{
	InputTag = DAGameplayTags::Input_Block;
	StaminaCost = 0.f;

	FGameplayTagContainer Assets;
	Assets.AddTag(DAGameplayTags::Ability_Block);
	SetAssetTags(Assets);

	ActivationOwnedTags.AddTag(DAGameplayTags::State_Blocking);
	ActivationOwnedTags.AddTag(DAGameplayTags::State_Stamina_RegenBlocked);

	// A swing or a dodge is a commitment: no guard until it is over (the input is retried then, if still held).
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Lockout_Guard);
}

float UDAGA_Block::ResolveParryWindowSeconds() const
{
	return FMath::Max(0.05f, FDACombatTuningSettings::Get(CombatTuning).ParryWindowSeconds);
}

bool UDAGA_Block::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const UDAAttributeSet* Attributes = ASC ? ASC->GetSet<UDAAttributeSet>() : nullptr;
	return !Attributes || Attributes->GetStamina() >= FDACombatTuningSettings::Get(CombatTuning).MinStaminaToGuard;
}

void UDAGA_Block::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UWorld* World = GetWorld();
	if (World && FDACombatRules::CanOpenParryWindow(World->GetTimeSeconds(), LastParryWindowTime, FDACombatTuningSettings::Get(CombatTuning)))
	{
		LastParryWindowTime = World->GetTimeSeconds();
		SetParryingTag(true);
		World->GetTimerManager().SetTimer(
			ParryTimerHandle,
			this,
			&UDAGA_Block::OnParryWindowExpired,
			ResolveParryWindowSeconds(),
			false);
	}
}

void UDAGA_Block::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UDAGA_Block::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ParryTimerHandle);
	}
	SetParryingTag(false);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UDAGA_Block::OnParryWindowExpired()
{
	SetParryingTag(false);
}

void UDAGA_Block::SetParryingTag(bool bActive)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC || bParryingApplied == bActive)
	{
		return;
	}
	bParryingApplied = bActive;
	if (bActive)
	{
		ASC->AddLooseGameplayTag(DAGameplayTags::State_Parrying);
	}
	else
	{
		ASC->RemoveLooseGameplayTag(DAGameplayTags::State_Parrying);
	}
}
