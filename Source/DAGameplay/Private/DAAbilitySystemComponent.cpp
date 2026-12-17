// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAbilitySystemComponent.h"
#include "Abilities/DAGameplayAbility.h"
#include "DAGameplay.h"

void UDAAbilitySystemComponent::GrantAbilities(const TArray<TSubclassOf<UGameplayAbility>>& Abilities)
{
	if (!IsOwnerActorAuthoritative() || bStartupAbilitiesGranted)
	{
		return;
	}
	bStartupAbilitiesGranted = true;

	for (const TSubclassOf<UGameplayAbility>& AbilityClass : Abilities)
	{
		if (!AbilityClass)
		{
			continue;
		}
		FGameplayAbilitySpec Spec(AbilityClass, 1, INDEX_NONE, GetOwner());
		if (const UDAGameplayAbility* DAAbility = Cast<UDAGameplayAbility>(Spec.Ability))
		{
			if (DAAbility->InputTag.IsValid())
			{
				Spec.GetDynamicSpecSourceTags().AddTag(DAAbility->InputTag);
			}
		}
		GiveAbility(Spec);
	}
}

void UDAAbilitySystemComponent::ApplyDefaultAttributes(TSubclassOf<UGameplayEffect> AttributeEffect)
{
	if (!IsOwnerActorAuthoritative())
	{
		return;
	}
	if (!AttributeEffect)
	{
		UE_LOG(LogDAGameplay, Warning, TEXT("%s has no default attribute effect"), *GetNameSafe(GetAvatarActor()));
		return;
	}
	FGameplayEffectContextHandle Context = MakeEffectContext();
	Context.AddSourceObject(GetAvatarActor());
	const FGameplayEffectSpecHandle Spec = MakeOutgoingSpec(AttributeEffect, 1.f, Context);
	if (Spec.IsValid())
	{
		ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	}
}

void UDAAbilitySystemComponent::AbilityInputPressed(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}
	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		if (!Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			continue;
		}
		AbilitySpecInputPressed(Spec);
		if (!Spec.IsActive())
		{
			TryActivateAbility(Spec.Handle);
		}
		else if (UGameplayAbility* Instance = Spec.GetPrimaryInstance())
		{
			InvokeReplicatedEvent(EAbilityGenericReplicatedEvent::InputPressed, Spec.Handle,
				Instance->GetCurrentActivationInfo().GetActivationPredictionKey());
		}
	}
}

void UDAAbilitySystemComponent::AbilityInputReleased(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}
	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		if (!Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			continue;
		}
		AbilitySpecInputReleased(Spec);
		if (Spec.IsActive())
		{
			if (UGameplayAbility* Instance = Spec.GetPrimaryInstance())
			{
				InvokeReplicatedEvent(EAbilityGenericReplicatedEvent::InputReleased, Spec.Handle,
					Instance->GetCurrentActivationInfo().GetActivationPredictionKey());
			}
		}
	}
}
