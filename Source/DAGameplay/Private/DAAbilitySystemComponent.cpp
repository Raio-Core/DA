// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAbilitySystemComponent.h"
#include "Abilities/DAGameplayAbility.h"
#include "Combat/DACombatTuning.h"
#include "DAAttributeSet.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "Engine/World.h"
#include "Stamina/DAStaminaRules.h"
#include "TimerManager.h"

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

bool UDAAbilitySystemComponent::SpendStamina(float Amount)
{
	const UDAAttributeSet* Attributes = GetSet<UDAAttributeSet>();
	if (!IsOwnerActorAuthoritative() || !Attributes || !(Amount > 0.f))
	{
		return false;
	}
	const FGameplayAttribute StaminaAttribute = UDAAttributeSet::GetStaminaAttribute();
	const float Base = GetNumericAttributeBase(StaminaAttribute);
	const bool bAffordable = DAStaminaRules::CanAfford(Base, Amount);
	SetNumericAttributeBase(StaminaAttribute, FMath::Max(0.f, Base - Amount));
	return bAffordable;
}

void UDAAbilitySystemComponent::StartStaminaRegen()
{
	UWorld* World = GetWorld();
	if (!IsOwnerActorAuthoritative() || !World || !GetSet<UDAAttributeSet>())
	{
		return;
	}

	if (!StaminaChangedHandle.IsValid())
	{
		StaminaChangedHandle = GetGameplayAttributeValueChangeDelegate(UDAAttributeSet::GetStaminaAttribute())
			.AddUObject(this, &UDAAbilitySystemComponent::OnStaminaChanged);
	}
	if (!PostureChangedHandle.IsValid())
	{
		PostureChangedHandle = GetGameplayAttributeValueChangeDelegate(UDAAttributeSet::GetPostureAttribute())
			.AddUObject(this, &UDAAbilitySystemComponent::OnPostureChanged);
	}

	// A fresh spawn starts with no pending delay.
	LastStaminaSpendTime = -1.0e9;
	LastPostureDamageTime = -1.0e9;
	LastStaminaRegenTime = World->GetTimeSeconds();
	if (!World->GetTimerManager().IsTimerActive(StaminaRegenTimer))
	{
		World->GetTimerManager().SetTimer(StaminaRegenTimer, this, &UDAAbilitySystemComponent::TickStaminaRegen,
			FMath::Max(StaminaRegenInterval, 0.02f), true);
	}
}

void UDAAbilitySystemComponent::StopStaminaRegen()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StaminaRegenTimer);
	}
	if (StaminaChangedHandle.IsValid())
	{
		GetGameplayAttributeValueChangeDelegate(UDAAttributeSet::GetStaminaAttribute()).Remove(StaminaChangedHandle);
		StaminaChangedHandle.Reset();
	}
	if (PostureChangedHandle.IsValid())
	{
		GetGameplayAttributeValueChangeDelegate(UDAAttributeSet::GetPostureAttribute()).Remove(PostureChangedHandle);
		PostureChangedHandle.Reset();
	}
}

void UDAAbilitySystemComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopStaminaRegen();
	Super::EndPlay(EndPlayReason);
}

void UDAAbilitySystemComponent::OnStaminaChanged(const FOnAttributeChangeData& Data)
{
	if (!bApplyingStaminaRegen && Data.NewValue < Data.OldValue)
	{
		if (const UWorld* World = GetWorld())
		{
			LastStaminaSpendTime = World->GetTimeSeconds();
		}
	}
}

void UDAAbilitySystemComponent::OnPostureChanged(const FOnAttributeChangeData& Data)
{
	if (!bApplyingPostureRegen && Data.NewValue < Data.OldValue)
	{
		if (const UWorld* World = GetWorld())
		{
			LastPostureDamageTime = World->GetTimeSeconds();
		}
	}
}

void UDAAbilitySystemComponent::TickStaminaRegen()
{
	const UWorld* World = GetWorld();
	const UDAAttributeSet* Attributes = GetSet<UDAAttributeSet>();
	if (!World || !Attributes)
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	const float DeltaSeconds = static_cast<float>(Now - LastStaminaRegenTime);
	LastStaminaRegenTime = Now;

	if (HasMatchingGameplayTag(DAGameplayTags::State_Dead) || HasMatchingGameplayTag(DAGameplayTags::State_Stamina_RegenBlocked))
	{
		return;
	}

	const float Current = Attributes->GetStamina();
	const float NewValue = DAStaminaRules::ComputeRegen(Current, Attributes->GetMaxStamina(),
		Attributes->GetStaminaRegenRate(), Attributes->GetStaminaRegenDelay(),
		static_cast<float>(Now - LastStaminaSpendTime), DeltaSeconds);

	if (NewValue > Current)
	{
		// Move the base value by the gained amount so any temporary Stamina modifiers stay intact.
		const FGameplayAttribute StaminaAttribute = UDAAttributeSet::GetStaminaAttribute();
		TGuardValue<bool> RegenGuard(bApplyingStaminaRegen, true);
		SetNumericAttributeBase(StaminaAttribute, GetNumericAttributeBase(StaminaAttribute) + (NewValue - Current));
	}

	if (!HasMatchingGameplayTag(DAGameplayTags::State_Dead)
		&& !HasMatchingGameplayTag(DAGameplayTags::State_Downed)
		&& !HasMatchingGameplayTag(DAGameplayTags::State_PostureBroken)
		&& !HasMatchingGameplayTag(DAGameplayTags::State_Blocking))
	{
		const FDACombatTuningSettings Tuning = CombatTuning ? CombatTuning->Settings : FDACombatTuningSettings();
		const float CurrentPosture = Attributes->GetPosture();
		const float NewPosture = FDACombatRules::ComputePostureRegen(
			CurrentPosture, Attributes->GetMaxPosture(),
			Tuning.PostureRegenPerSecond, Tuning.PostureRegenDelaySeconds,
			static_cast<float>(Now - LastPostureDamageTime), DeltaSeconds);
		if (NewPosture > CurrentPosture)
		{
			const FGameplayAttribute PostureAttribute = UDAAttributeSet::GetPostureAttribute();
			TGuardValue<bool> PostureGuard(bApplyingPostureRegen, true);
			SetNumericAttributeBase(PostureAttribute, GetNumericAttributeBase(PostureAttribute) + (NewPosture - CurrentPosture));
		}
	}
}
