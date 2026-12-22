// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Effects/DAExecCalc_Damage.h"
#include "AbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayEffectContext.h"
#include "DAGameplayTags.h"
#include "Dice/DADiceSubsystem.h"
#include "Items/DAWeaponTypes.h"
#include "Parties/DAPartySubsystem.h"
#include "Season/DASeasonSubsystem.h"

namespace
{
	struct FDADamageStatics
	{
		DECLARE_ATTRIBUTE_CAPTUREDEF(CritChance);
		DECLARE_ATTRIBUTE_CAPTUREDEF(CritDamage);
		DECLARE_ATTRIBUTE_CAPTUREDEF(DamageReduction);

		FDADamageStatics()
		{
			DEFINE_ATTRIBUTE_CAPTUREDEF(UDAAttributeSet, CritChance, Source, true);
			DEFINE_ATTRIBUTE_CAPTUREDEF(UDAAttributeSet, CritDamage, Source, true);
			DEFINE_ATTRIBUTE_CAPTUREDEF(UDAAttributeSet, DamageReduction, Target, false);
		}
	};

	const FDADamageStatics& DamageStatics()
	{
		static FDADamageStatics Statics;
		return Statics;
	}
}

UDAExecCalc_Damage::UDAExecCalc_Damage()
{
	RelevantAttributesToCapture.Add(DamageStatics().CritChanceDef);
	RelevantAttributesToCapture.Add(DamageStatics().CritDamageDef);
	RelevantAttributesToCapture.Add(DamageStatics().DamageReductionDef);
}

void UDAExecCalc_Damage::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();

	FAggregatorEvaluateParameters EvalParams;
	EvalParams.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	EvalParams.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	// Dodge i-frames or timed parry window: the server ignores HP damage entirely.
	if (EvalParams.TargetTags && (EvalParams.TargetTags->HasTagExact(DAGameplayTags::State_Invulnerable)
		|| EvalParams.TargetTags->HasTagExact(DAGameplayTags::State_Parrying)))
	{
		return;
	}

	// Partymates: no damage unless the party rules allow friendly fire where the target stands. Like the i-frames,
	// the hit is ignored entirely, so it also never reaches infamy's self-defence tracking.
	{
		const UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
		AActor* TargetActor = TargetASC ? TargetASC->GetAvatarActor() : nullptr;
		AActor* SourceActor = Spec.GetContext().GetOriginalInstigator();
		const UDAPartySubsystem* Parties = TargetActor ? UDAPartySubsystem::Get(TargetActor) : nullptr;
		if (Parties && Parties->IsDamageBlocked(SourceActor, TargetActor))
		{
			return;
		}
	}

	float Damage = FMath::Max(Spec.GetSetByCallerMagnitude(DAGameplayTags::Data_Damage, false, 0.f), 0.f);

	float CritChance = 0.f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().CritChanceDef, EvalParams, CritChance);
	float CritDamage = 0.f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().CritDamageDef, EvalParams, CritDamage);
	float DamageReduction = 0.f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().DamageReductionDef, EvalParams, DamageReduction);

	bool bCritical = FMath::FRandRange(0.f, 100.f) < FMath::Clamp(CritChance, 0.f, 100.f);
	if (UDADiceSubsystem* Dice = UDADiceSubsystem::Get(ExecutionParams.GetTargetAbilitySystemComponent()
		? ExecutionParams.GetTargetAbilitySystemComponent()->GetAvatarActor() : nullptr))
	{
		if (Dice->IsDnDRollsEnabled())
		{
			const int32 AttackMod = FMath::RoundToInt(FMath::Clamp(CritChance, 0.f, 100.f) / 5.f);
			const int32 DefenseDC = 10 + FMath::RoundToInt(FMath::Clamp(DamageReduction, 0.f, 100.f) / 10.f);
			const FDADiceRollResult AttackRoll = Dice->PerformSkillCheck(TEXT("Attack"), AttackMod, DefenseDC);
			if (AttackRoll.bCriticalSuccess)
			{
				bCritical = true;
				Damage *= 1.25f;
			}
			else if (AttackRoll.bCriticalFailure)
			{
				bCritical = false;
				Damage *= 0.25f;
			}
			else if (!AttackRoll.bSuccess)
			{
				bCritical = false;
				Damage *= 0.55f;
			}
		}
	}
	if (bCritical)
	{
		Damage *= 1.f + FMath::Max(CritDamage, 0.f) / 100.f;
	}
	if (FDAGameplayEffectContext* Context = FDAGameplayEffectContext::Get(Spec.GetContext()))
	{
		Context->SetIsCriticalHit(bCritical);
	}

	// Weapon against armour: the blow's damage type (a dynamic asset tag on the spec) against the target's heaviest
	// armour (an Armour.Class.* tag the server sets from worn gear or the enemy definition). No type tag = no change.
	EDADamageType DamageType;
	if (FDAWeaponRules::FindDamageType(Spec.GetDynamicAssetTags(), DamageType))
	{
		const EDAArmourClass Armour = EvalParams.TargetTags ? FDAWeaponRules::ArmourFromTags(*EvalParams.TargetTags) : EDAArmourClass::None;
		Damage *= FDAWeaponRules::ArmourMultiplier(DamageType, Armour);
	}

	// Active block mitigation (75% default) when not posture-broken.
	if (EvalParams.TargetTags && EvalParams.TargetTags->HasTagExact(DAGameplayTags::State_Blocking)
		&& !EvalParams.TargetTags->HasTagExact(DAGameplayTags::State_PostureBroken))
	{
		Damage *= 0.25f;
	}

	// Seasonal PvP rule: scales player-on-player hits by the zone tier the target stands in. 1 for anything else.
	const UAbilitySystemComponent* SourceASC = ExecutionParams.GetSourceAbilitySystemComponent();
	const UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
	Damage *= UDASeasonSubsystem::GetPvPDamageMultiplier(SourceASC ? SourceASC->GetAvatarActor() : nullptr,
		TargetASC ? TargetASC->GetAvatarActor() : nullptr);

	Damage *= 1.f - FMath::Clamp(DamageReduction, 0.f, 100.f) / 100.f;

	if (Damage > 0.f)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
			UDAAttributeSet::GetIncomingDamageAttribute(), EGameplayModOp::Additive, Damage));
	}
}
