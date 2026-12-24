// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Effects/DAExecCalc_Damage.h"
#include "AbilitySystemComponent.h"
#include "Combat/DADamageTypes.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayEffectContext.h"
#include "DAGameplayTags.h"
#include "Dice/DADiceSubsystem.h"
#include "GameFramework/Actor.h"
#include "Items/DAEquipmentComponent.h"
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

	// Dodge i-frames: the server ignores HP damage entirely. Parry, block and posture are settled before this effect is
	// made (FDACombatHits::ServerApply), so the damage passed in is already what gets past the guard.
	if (EvalParams.TargetTags && EvalParams.TargetTags->HasTagExact(DAGameplayTags::State_Invulnerable))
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
	// Each step's share, kept for the death replay.
	FDADamageBreakdown Breakdown;
	auto Ratio = [](float After, float Before) { return Before > 0.f ? After / Before : 1.f; };
	const float BeforeRoll = Damage;

	float CritChance = 0.f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().CritChanceDef, EvalParams, CritChance);
	float CritDamage = 0.f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().CritDamageDef, EvalParams, CritDamage);
	float DamageReduction = 0.f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().DamageReductionDef, EvalParams, DamageReduction);

	float CriticalMultiplier = 1.f;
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
				CriticalMultiplier = 1.25f;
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
	Breakdown.Roll = Ratio(Damage, BeforeRoll);
	if (bCritical)
	{
		CriticalMultiplier *= 1.f + FMath::Max(CritDamage, 0.f) / 100.f;
		Damage *= CriticalMultiplier;
		Breakdown.Critical = CriticalMultiplier;
	}
	const float BeforeArmour = Damage;
	if (FDAGameplayEffectContext* Context = FDAGameplayEffectContext::Get(Spec.GetContext()))
	{
		Context->SetIsCriticalHit(bCritical);
		Context->SetCriticalMultiplier(CriticalMultiplier);
	}

	// Damage type against resistance: the blow's primary type (a dynamic asset tag on the spec) and minor type (a
	// magnitude under its type tag) against what the target's gear or enemy definition resists. A target nobody set
	// resistances on goes by its Armour.Class.* tag. No type tag = no change.
	EDADamageType DamageType;
	if (FDAWeaponRules::FindDamageType(Spec.GetDynamicAssetTags(), DamageType))
	{
		const FDADamageTypeSettings& TypeSettings = FDADamageTypeSettings::Get();
		EDADamageType MinorType = DamageType;
		float MinorShare = 0.f;
		for (const EDADamageType Type : FDADamageRules::AllTypes())
		{
			const float Share = Spec.GetSetByCallerMagnitude(FDAWeaponRules::DamageTypeTag(Type), false, 0.f);
			if (Share > MinorShare)
			{
				MinorType = Type;
				MinorShare = Share;
			}
		}
		const UDAAbilitySystemComponent* Defender = Cast<UDAAbilitySystemComponent>(ExecutionParams.GetTargetAbilitySystemComponent());
		const TOptional<FDADamageResistances> Known = Defender ? Defender->GetDamageResistances() : TOptional<FDADamageResistances>();
		const EDAArmourClass Armour = EvalParams.TargetTags ? FDAWeaponRules::ArmourFromTags(*EvalParams.TargetTags) : EDAArmourClass::None;
		Damage *= FDADamageRules::HitMultiplier(DamageType, MinorType, MinorShare,
			Known.IsSet() ? Known.GetValue() : TypeSettings.GetArmour(Armour), TypeSettings);
	}

	Breakdown.Armour = Ratio(Damage, BeforeArmour);

	// Seasonal PvP rule: scales player-on-player hits by the zone tier the target stands in. 1 for anything else.
	const UAbilitySystemComponent* SourceASC = ExecutionParams.GetSourceAbilitySystemComponent();
	const UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
	Breakdown.Rules = UDASeasonSubsystem::GetPvPDamageMultiplier(SourceASC ? SourceASC->GetAvatarActor() : nullptr,
		TargetASC ? TargetASC->GetAvatarActor() : nullptr);
	Damage *= Breakdown.Rules;

	Breakdown.Reduction = 1.f - FMath::Clamp(DamageReduction, 0.f, 100.f) / 100.f;
	Damage *= Breakdown.Reduction;
	if (FDAGameplayEffectContext* Context = FDAGameplayEffectContext::Get(Spec.GetContext()))
	{
		Context->SetBreakdown(Breakdown);
	}

	if (Damage > 0.f)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
			UDAAttributeSet::GetIncomingDamageAttribute(), EGameplayModOp::Additive, Damage));
	}
}
