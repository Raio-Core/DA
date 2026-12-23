// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAbilitySystemComponent.h"
#include "Abilities/DAGA_Dodge.h"
#include "Abilities/DAGameplayAbility.h"
#include "Combat/DACombatTuning.h"
#include "DAAttributeSet.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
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
			if (TryActivateAbility(Spec.Handle))
			{
				RefusedInputs.RemoveTag(InputTag);
			}
			else
			{
				RefusedInputs.AddTag(InputTag);
			}
		}
		else if (UGameplayAbility* Instance = Spec.GetPrimaryInstance())
		{
			InvokeReplicatedEvent(EAbilityGenericReplicatedEvent::InputPressed, Spec.Handle,
				Instance->GetCurrentActivationInfo().GetActivationPredictionKey());
		}
	}
}

void UDAAbilitySystemComponent::RetryRefusedInput(const FGameplayTag& InputTag)
{
	if (InputTag.IsValid() && RefusedInputs.HasTagExact(InputTag))
	{
		AbilityInputPressed(InputTag);
	}
}

void UDAAbilitySystemComponent::AbilityInputReleased(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}
	RefusedInputs.RemoveTag(InputTag);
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

float UDAAbilitySystemComponent::GetDodgeCooldownRemaining() const
{
	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		if (const UDAGA_Dodge* Dodge = Cast<UDAGA_Dodge>(Spec.GetPrimaryInstance()))
		{
			return Dodge->GetDodgeCooldownRemaining();
		}
	}
	return 0.f;
}

void UDAAbilitySystemComponent::MulticastDodged_Implementation(TSubclassOf<UDAGA_Dodge> DodgeClass)
{
	const APawn* Dodger = Cast<APawn>(GetAvatarActor());
	if (DodgeClass && Dodger && !Dodger->IsLocallyControlled())
	{
		GetDefault<UDAGA_Dodge>(DodgeClass)->PlayDodgeSound(Dodger);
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
}

void UDAAbilitySystemComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopStaminaRegen();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StaggerTimer);
	}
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

void UDAAbilitySystemComponent::ServerDamagePosture(float Amount, AActor* PostureInstigator)
{
	const UDAAttributeSet* Attributes = GetSet<UDAAttributeSet>();
	if (!IsOwnerActorAuthoritative() || !Attributes || !(Amount > 0.f) || Attributes->GetPosture() <= 0.f
		|| HasMatchingGameplayTag(DAGameplayTags::State_PostureBroken))
	{
		return;
	}
	if (const UWorld* World = GetWorld())
	{
		LastPostureDamageTime = World->GetTimeSeconds();
	}
	const FGameplayAttribute PostureAttribute = UDAAttributeSet::GetPostureAttribute();
	SetNumericAttributeBase(PostureAttribute, FMath::Max(0.f, GetNumericAttributeBase(PostureAttribute) - Amount));
	if (Attributes->GetPosture() <= 0.f)
	{
		EndStagger(); // The longer stun takes over.
		// The owner's handler sets State.PostureBroken, times it and restores posture afterwards.
		Attributes->OnPostureBroken.Broadcast(PostureInstigator);
	}
}

void UDAAbilitySystemComponent::ServerBreakPosture(AActor* PostureInstigator)
{
	ServerDamagePosture(TNumericLimits<float>::Max(), PostureInstigator);
}

void UDAAbilitySystemComponent::ServerStaggerFromParry(const FDACombatTuningSettings& Tuning, AActor* Parrier)
{
	UWorld* World = GetWorld();
	if (!World || !IsOwnerActorAuthoritative() || ParryStaggerScale <= 0.f
		|| HasMatchingGameplayTag(DAGameplayTags::State_Dead)
		|| HasMatchingGameplayTag(DAGameplayTags::State_Downed))
	{
		return;
	}
	if (Tuning.RiposteWindowSeconds > 0.f)
	{
		RiposteOpenUntil = World->GetTimeSeconds() + Tuning.RiposteWindowSeconds * ParryStaggerScale;
		RiposteOwner = Parrier;
	}

	const float Seconds = Tuning.ParryStaggerSeconds * ParryStaggerScale;
	if (Seconds <= 0.f || HasMatchingGameplayTag(DAGameplayTags::State_PostureBroken))
	{
		return;
	}

	FGameplayTagContainer LockedAbilities;
	auto Lock = [this, &LockedAbilities](bool bLocked, const FGameplayTag& Lockout, std::initializer_list<FGameplayTag> Abilities)
	{
		SetLooseGameplayTagCount(Lockout, bLocked ? 1 : 0, EGameplayTagReplicationState::TagOnly);
		if (bLocked)
		{
			for (const FGameplayTag& Ability : Abilities)
			{
				LockedAbilities.AddTag(Ability);
			}
		}
	};
	Lock(Tuning.bParryStaggerLocksAttacks, DAGameplayTags::State_Lockout_Attack, { DAGameplayTags::Ability_Melee_Light, DAGameplayTags::Ability_Melee_Heavy });
	Lock(Tuning.bParryStaggerLocksGuard, DAGameplayTags::State_Lockout_Guard, { DAGameplayTags::Ability_Block });
	Lock(Tuning.bParryStaggerLocksDodge, DAGameplayTags::State_Lockout_Dodge, { DAGameplayTags::Ability_Dodge });
	Lock(Tuning.bParryStaggerLocksHealing, DAGameplayTags::State_Lockout_Heal, { DAGameplayTags::Ability_Heal });
	if (!LockedAbilities.IsEmpty())
	{
		CancelAbilities(&LockedAbilities);
	}

	// Last, so whoever listens to it already sees the lockouts.
	SetLooseGameplayTagCount(DAGameplayTags::State_Staggered, 1, EGameplayTagReplicationState::TagOnly);
	World->GetTimerManager().SetTimer(StaggerTimer, this, &UDAAbilitySystemComponent::EndStagger, Seconds, false);
}

void UDAAbilitySystemComponent::EndStagger()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StaggerTimer);
	}
	if (!IsOwnerActorAuthoritative() || !HasMatchingGameplayTag(DAGameplayTags::State_Staggered))
	{
		return;
	}
	const FGameplayTag Tags[] = { DAGameplayTags::State_Lockout_Attack, DAGameplayTags::State_Lockout_Guard,
		DAGameplayTags::State_Lockout_Dodge, DAGameplayTags::State_Lockout_Heal, DAGameplayTags::State_Staggered };
	for (const FGameplayTag& Tag : Tags)
	{
		SetLooseGameplayTagCount(Tag, 0, EGameplayTagReplicationState::TagOnly);
	}
}

void UDAAbilitySystemComponent::ServerClearStagger()
{
	EndStagger();
	ServerCloseRiposte();
}

bool UDAAbilitySystemComponent::IsOpenToRiposte(const AActor* Attacker, bool bOnlyByParrier) const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < RiposteOpenUntil
		&& (!bOnlyByParrier || (Attacker && RiposteOwner.Get() == Attacker));
}

void UDAAbilitySystemComponent::ServerCloseRiposte()
{
	RiposteOpenUntil = -1.0e9;
	RiposteOwner.Reset();
}

void UDAAbilitySystemComponent::StepPostureRegen(float DeltaSeconds)
{
	const UWorld* World = GetWorld();
	const UDAAttributeSet* Attributes = GetSet<UDAAttributeSet>();
	if (!World || !Attributes || !IsOwnerActorAuthoritative()
		|| HasMatchingGameplayTag(DAGameplayTags::State_Dead)
		|| HasMatchingGameplayTag(DAGameplayTags::State_Downed)
		|| HasMatchingGameplayTag(DAGameplayTags::State_PostureBroken)
		|| HasMatchingGameplayTag(DAGameplayTags::State_Blocking))
	{
		return;
	}
	const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(CombatTuning);
	const float Current = Attributes->GetPosture();
	const float NewValue = FDACombatRules::ComputePostureRegen(Current, Attributes->GetMaxPosture(),
		Tuning.PostureRegenPerSecond, Tuning.PostureRegenDelaySeconds,
		static_cast<float>(World->GetTimeSeconds() - LastPostureDamageTime), DeltaSeconds);
	if (NewValue > Current)
	{
		const FGameplayAttribute PostureAttribute = UDAAttributeSet::GetPostureAttribute();
		SetNumericAttributeBase(PostureAttribute, GetNumericAttributeBase(PostureAttribute) + (NewValue - Current));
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

	StepPostureRegen(DeltaSeconds);
}
