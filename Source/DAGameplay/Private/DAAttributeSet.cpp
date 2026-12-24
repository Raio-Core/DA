// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAttributeSet.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "DAVitalRules.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

FDAOnAnyDamageTaken UDAAttributeSet::OnAnyDamageTakenNative;

UDAAttributeSet::UDAAttributeSet()
{
	InitHealth(100.f);
	InitMaxHealth(100.f);
	InitStamina(100.f);
	InitMaxStamina(100.f);
	InitStaminaRegenRate(15.f);
	InitStaminaRegenDelay(1.f);
	InitMana(50.f);
	InitMaxMana(50.f);
	InitPosture(100.f);
	InitMaxPosture(100.f);
	InitMoveSpeedScale(1.f);
}

void UDAAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, Shield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, MaxShield, COND_None, REPNOTIFY_Always);
	// Only the owner needs its own resources and combat stats; others see Health/Shield.
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, Stamina, COND_OwnerOnly, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, MaxStamina, COND_OwnerOnly, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, StaminaRegenRate, COND_OwnerOnly, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, StaminaRegenDelay, COND_OwnerOnly, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, Mana, COND_OwnerOnly, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, MaxMana, COND_OwnerOnly, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, MoveSpeedScale, COND_OwnerOnly, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, DamageReduction, COND_OwnerOnly, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, CritChance, COND_OwnerOnly, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, CritDamage, COND_OwnerOnly, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, Posture, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UDAAttributeSet, MaxPosture, COND_None, REPNOTIFY_Always);
}

void UDAAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetShieldAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxShield());
	}
	else if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxStamina());
	}
	else if (Attribute == GetManaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxMana());
	}
	else if (Attribute == GetPostureAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxPosture());
	}
	else if (Attribute == GetMaxPostureAttribute())
	{
		NewValue = DAVitalRules::ClampMax(NewValue, 1.f);
	}
	else if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = DAVitalRules::ClampMax(NewValue, DAVitalRules::MinMaxHealth);
	}
	else if (Attribute == GetMaxStaminaAttribute())
	{
		NewValue = DAVitalRules::ClampMax(NewValue, DAVitalRules::MinMaxStamina);
	}
	else if (Attribute == GetMaxShieldAttribute() || Attribute == GetMaxManaAttribute())
	{
		NewValue = DAVitalRules::ClampMax(NewValue, 0.f);
	}
	else if (Attribute == GetStaminaRegenRateAttribute() || Attribute == GetStaminaRegenDelayAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
	else if (Attribute == GetMoveSpeedScaleAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.1f, 3.f);
	}
	else if (Attribute == GetDamageReductionAttribute() || Attribute == GetCritChanceAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, 100.f);
	}
}

void UDAAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);

	// Alive or steady again, however it happened (a revive and a posture reset set the value directly, not through an
	// effect), so the next time it reaches zero counts.
	if (Attribute == GetHealthAttribute() && NewValue > 0.f)
	{
		bOutOfHealth = false;
	}
	else if (Attribute == GetPostureAttribute() && NewValue > 0.f)
	{
		bPostureBroken = false;
	}

	// A max value dropping (gear taken off, a debuff) pulls its current value down with it.
	// Raising a max never refills the current value.
	if (Attribute == GetMaxHealthAttribute())
	{
		ClampCurrentToMax(GetHealthAttribute(), NewValue);
	}
	else if (Attribute == GetMaxShieldAttribute())
	{
		ClampCurrentToMax(GetShieldAttribute(), NewValue);
	}
	else if (Attribute == GetMaxStaminaAttribute())
	{
		ClampCurrentToMax(GetStaminaAttribute(), NewValue);
	}
	else if (Attribute == GetMaxManaAttribute())
	{
		ClampCurrentToMax(GetManaAttribute(), NewValue);
	}
	else if (Attribute == GetMaxPostureAttribute())
	{
		ClampCurrentToMax(GetPostureAttribute(), NewValue);
	}
}

void UDAAttributeSet::ClampCurrentToMax(const FGameplayAttribute& Current, float NewMax)
{
	// Server only. Clients get the clamped value by replication, and also run this callback while replicated
	// values arrive, when max and current can briefly disagree.
	const AActor* OwningActor = GetOwningActor();
	if (!OwningActor || !OwningActor->HasAuthority())
	{
		return;
	}
	UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}
	const float CurrentValue = Current.GetNumericValue(this);
	const float Clamped = DAVitalRules::CurrentAfterMaxChange(CurrentValue, NewMax);
	if (Clamped < CurrentValue)
	{
		ASC->ApplyModToAttribute(Current, EGameplayModOp::Override, Clamped);
	}
}

void UDAAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	const FGameplayAttribute& Attribute = Data.EvaluatedData.Attribute;
	if (Attribute == GetIncomingDamageAttribute())
	{
		HandleIncomingDamage(Data);
	}
	else if (Attribute == GetIncomingPostureDamageAttribute())
	{
		HandleIncomingPostureDamage(Data);
	}
	else if (Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.f, GetMaxHealth()));
	}
	else if (Attribute == GetStaminaAttribute())
	{
		SetStamina(FMath::Clamp(GetStamina(), 0.f, GetMaxStamina()));
	}
	else if (Attribute == GetManaAttribute())
	{
		SetMana(FMath::Clamp(GetMana(), 0.f, GetMaxMana()));
	}
	else if (Attribute == GetPostureAttribute())
	{
		SetPosture(FMath::Clamp(GetPosture(), 0.f, GetMaxPosture()));
	}

	if (GetHealth() > 0.f)
	{
		bOutOfHealth = false;
	}
	if (GetPosture() > 0.f)
	{
		bPostureBroken = false;
	}
}

void UDAAttributeSet::HandleIncomingDamage(const FGameplayEffectModCallbackData& Data)
{
	const float Damage = GetIncomingDamage();
	SetIncomingDamage(0.f);
	if (Damage <= 0.f)
	{
		return;
	}
	// Dodge i-frames. Parries and blocks are settled in FDACombatHits::ServerApply, which knows where the hit came from.
	if (Data.Target.HasMatchingGameplayTag(DAGameplayTags::State_Invulnerable))
	{
		UE_LOG(LogDAGameplay, Verbose, TEXT("%s avoided %.1f damage (invulnerable)"), *GetNameSafe(GetOwningActor()), Damage);
		return;
	}

	// Shield absorbs first; whatever it cannot absorb goes to Health.
	const float Absorbed = FMath::Min(GetShield(), Damage);
	const float Overflow = Damage - Absorbed;
	SetShield(GetShield() - Absorbed);
	SetHealth(FMath::Clamp(GetHealth() - Overflow, 0.f, GetMaxHealth()));

	AActor* Instigator = Data.EffectSpec.GetContext().GetOriginalInstigator();
	UE_LOG(LogDAGameplay, Log, TEXT("%s took %.1f damage (shield %.1f, health %.1f) from %s"),
		*GetNameSafe(GetOwningActor()), Damage, Absorbed, Overflow, *GetNameSafe(Instigator));

	if (const AActor* Owner = GetOwningActor(); Owner && Owner->HasAuthority())
	{
		OnAnyDamageTakenNative.Broadcast(GetOwningActor(), Instigator, Damage);
	}

	if (GetHealth() <= 0.f && !bOutOfHealth)
	{
		bOutOfHealth = true;
		OnOutOfHealth.Broadcast(Instigator, Damage);
	}
}

void UDAAttributeSet::HandleIncomingPostureDamage(const FGameplayEffectModCallbackData& Data)
{
	const float PostureDmg = GetIncomingPostureDamage();
	SetIncomingPostureDamage(0.f);
	if (PostureDmg <= 0.f)
	{
		return;
	}

	SetPosture(FMath::Clamp(GetPosture() - PostureDmg, 0.f, GetMaxPosture()));
	AActor* Instigator = Data.EffectSpec.GetContext().GetOriginalInstigator();
	if (GetPosture() <= 0.f && !bPostureBroken)
	{
		bPostureBroken = true;
		OnPostureBroken.Broadcast(Instigator);
	}
}

void UDAAttributeSet::ForceOutOfHealth(AActor* Instigator)
{
	const AActor* Owner = GetOwningActor();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}
	const float Taken = GetHealth() + GetShield();
	SetShield(0.f);
	SetHealth(0.f);
	if (!bOutOfHealth)
	{
		bOutOfHealth = true;
		OnOutOfHealth.Broadcast(Instigator, Taken);
	}
}

void UDAAttributeSet::OnRep_Health(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, Health, OldValue); }
void UDAAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, MaxHealth, OldValue); }
void UDAAttributeSet::OnRep_Shield(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, Shield, OldValue); }
void UDAAttributeSet::OnRep_MaxShield(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, MaxShield, OldValue); }
void UDAAttributeSet::OnRep_Stamina(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, Stamina, OldValue); }
void UDAAttributeSet::OnRep_MaxStamina(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, MaxStamina, OldValue); }
void UDAAttributeSet::OnRep_StaminaRegenRate(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, StaminaRegenRate, OldValue); }
void UDAAttributeSet::OnRep_StaminaRegenDelay(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, StaminaRegenDelay, OldValue); }
void UDAAttributeSet::OnRep_Mana(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, Mana, OldValue); }
void UDAAttributeSet::OnRep_MaxMana(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, MaxMana, OldValue); }
void UDAAttributeSet::OnRep_MoveSpeedScale(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, MoveSpeedScale, OldValue); }
void UDAAttributeSet::OnRep_DamageReduction(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, DamageReduction, OldValue); }
void UDAAttributeSet::OnRep_CritChance(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, CritChance, OldValue); }
void UDAAttributeSet::OnRep_CritDamage(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, CritDamage, OldValue); }
void UDAAttributeSet::OnRep_Posture(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, Posture, OldValue); }
void UDAAttributeSet::OnRep_MaxPosture(const FGameplayAttributeData& OldValue) const { GAMEPLAYATTRIBUTE_REPNOTIFY(UDAAttributeSet, MaxPosture, OldValue); }
