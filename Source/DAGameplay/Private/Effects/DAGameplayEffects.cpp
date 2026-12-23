// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Effects/DAGameplayEffects.h"
#include "Effects/DAExecCalc_Damage.h"
#include "Effects/DAMMC_StaminaCost.h"
#include "DAAttributeSet.h"

UDAGE_Damage::UDAGE_Damage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayEffectExecutionDefinition Execution;
	Execution.CalculationClass = UDAExecCalc_Damage::StaticClass();
	Executions.Add(Execution);
}

UDAGE_StaminaCost::UDAGE_StaminaCost()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FCustomCalculationBasedFloat CostCalc;
	CostCalc.CalculationClassMagnitude = UDAMMC_StaminaCost::StaticClass();

	FGameplayModifierInfo Info;
	Info.Attribute = UDAAttributeSet::GetStaminaAttribute();
	Info.ModifierOp = EGameplayModOp::Additive;
	Info.ModifierMagnitude = FGameplayEffectModifierMagnitude(CostCalc);
	Modifiers.Add(Info);
}

namespace
{
	void AddOverride(TArray<FGameplayModifierInfo>& Modifiers, const FGameplayAttribute& Attribute, float Value)
	{
		FGameplayModifierInfo Info;
		Info.Attribute = Attribute;
		Info.ModifierOp = EGameplayModOp::Override;
		Info.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Value));
		Modifiers.Add(Info);
	}
}

UDAGE_PlayerDefaultAttributes::UDAGE_PlayerDefaultAttributes()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	// Max values first so the clamps on current values use the new maxima.
	AddOverride(Modifiers, UDAAttributeSet::GetMaxHealthAttribute(), 100.f);
	AddOverride(Modifiers, UDAAttributeSet::GetHealthAttribute(), 100.f);
	AddOverride(Modifiers, UDAAttributeSet::GetMaxShieldAttribute(), 50.f);
	AddOverride(Modifiers, UDAAttributeSet::GetShieldAttribute(), 0.f);
	AddOverride(Modifiers, UDAAttributeSet::GetMaxStaminaAttribute(), 100.f);
	AddOverride(Modifiers, UDAAttributeSet::GetStaminaAttribute(), 100.f);
	AddOverride(Modifiers, UDAAttributeSet::GetStaminaRegenRateAttribute(), 15.f);
	AddOverride(Modifiers, UDAAttributeSet::GetStaminaRegenDelayAttribute(), 1.f);
	AddOverride(Modifiers, UDAAttributeSet::GetMaxManaAttribute(), 50.f);
	AddOverride(Modifiers, UDAAttributeSet::GetManaAttribute(), 50.f);
	AddOverride(Modifiers, UDAAttributeSet::GetMaxPostureAttribute(), 100.f);
	AddOverride(Modifiers, UDAAttributeSet::GetPostureAttribute(), 100.f);
	AddOverride(Modifiers, UDAAttributeSet::GetDamageReductionAttribute(), 0.f);
	AddOverride(Modifiers, UDAAttributeSet::GetCritChanceAttribute(), 10.f);
	AddOverride(Modifiers, UDAAttributeSet::GetCritDamageAttribute(), 50.f);
}
