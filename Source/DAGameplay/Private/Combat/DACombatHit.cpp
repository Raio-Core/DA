// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DACombatHit.h"
#include "AbilitySystemComponent.h"
#include "Combat/DACombatCues.h"
#include "Combat/DACombatTuning.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "Effects/DAGameplayEffects.h"
#include "GameFramework/Actor.h"
#include "Parties/DAPartySubsystem.h"
#include "Season/DASeasonSubsystem.h"
#include "Skills/DASkillComponent.h"
#include "Skills/DASkillSubsystem.h"

static EDACombatHitOutcome ResolveHit(UAbilitySystemComponent& SourceASC, UAbilitySystemComponent& TargetASC, const FDACombatHit& Hit)
{
	AActor* Target = TargetASC.GetAvatarActor();
	if (!TargetASC.IsOwnerActorAuthoritative() || !Target
		|| TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_Dead))
	{
		return EDACombatHitOutcome::NoTarget;
	}
	const bool bDowned = TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_Downed);
	if (bDowned && !Hit.bCanExecute)
	{
		return EDACombatHitOutcome::NoTarget;
	}
	if (TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_Invulnerable))
	{
		return EDACombatHitOutcome::Avoided;
	}
	// The damage effect checks this too, but by then the hit would already have cost a partymate stamina and posture.
	AActor* Attacker = SourceASC.GetAvatarActor();
	const UDAPartySubsystem* Parties = UDAPartySubsystem::Get(Target);
	if (Parties && Parties->IsDamageBlocked(Attacker, Target))
	{
		return EDACombatHitOutcome::Avoided;
	}

	const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(Hit.Tuning);
	if (bDowned)
	{
		// No damage effect runs here, so ask the season's zone rules directly: where players can't hurt each other, no executions.
		UDAAbilitySystemComponent* Victim = Cast<UDAAbilitySystemComponent>(&TargetASC);
		if (!Victim || !Tuning.bHeavyAttackExecutes || UDASeasonSubsystem::GetPvPDamageMultiplier(Attacker, Target) <= 0.f)
		{
			return EDACombatHitOutcome::NoTarget;
		}
		Victim->OnExecuted.Broadcast(Attacker);
		return EDACombatHitOutcome::Executed;
	}

	const UDAAttributeSet* TargetAttributes = TargetASC.GetSet<UDAAttributeSet>();
	const bool bGuardFacesHit = FDACombatRules::IsInGuardArc(
		Target->GetActorLocation(), Target->GetActorForwardVector(), Hit.Origin, Tuning.GuardArcDegrees);

	UDAAbilitySystemComponent* Defender = Cast<UDAAbilitySystemComponent>(&TargetASC);
	const bool bRiposte = Hit.bMelee && Defender && Defender->IsOpenToRiposte(Attacker, Tuning.bRiposteOnlyByParrier);

	const FDADefenseResolution Defense = FDACombatRules::ResolveDefense(
		Hit.Damage,
		/*bDefenderInvulnerable*/ false,
		bGuardFacesHit && TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_Parrying),
		bGuardFacesHit && TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_Blocking),
		Hit.bHeavy,
		TargetAttributes ? TargetAttributes->GetPosture() : 0.f,
		TargetAttributes ? TargetAttributes->GetStamina() : 0.f,
		Tuning,
		TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_PostureBroken),
		bRiposte);

	if (Defense.bParried)
	{
		if (UDAAbilitySystemComponent* Source = Hit.bMelee ? Cast<UDAAbilitySystemComponent>(&SourceASC) : nullptr)
		{
			// Posture first: if this breaks it, the longer stun replaces the stagger.
			Source->ServerDamagePosture(Defense.AttackerPostureDamage, Target);
			if (Attacker && (Tuning.ParryStaggerMaxDistance <= 0.f
				|| FVector::Dist2D(Attacker->GetActorLocation(), Target->GetActorLocation()) <= Tuning.ParryStaggerMaxDistance))
			{
				Source->ServerStaggerFromParry(Tuning, Target);
			}
		}
		return EDACombatHitOutcome::Parried;
	}

	if (Defender)
	{
		if (bRiposte && !Defense.bBlocked && Tuning.bRiposteEndsOnHit)
		{
			Defender->ServerCloseRiposte();
		}
		if (Defense.DefenderStaminaCost > 0.f)
		{
			Defender->SpendStamina(Defense.DefenderStaminaCost);
		}
		if (Defense.bPostureBroken)
		{
			// A guard also breaks when stamina runs out, with posture to spare: take whatever is left.
			Defender->ServerBreakPosture(Attacker);
		}
		else if (Defense.DefenderPostureDamage > 0.f)
		{
			Defender->ServerDamagePosture(Defense.DefenderPostureDamage, Attacker);
		}
	}

	FGameplayEffectContextHandle Context = SourceASC.MakeEffectContext();
	if (Hit.HitResult.IsSet())
	{
		Context.AddHitResult(Hit.HitResult.GetValue());
	}
	Context.AddSourceObject(Hit.SourceObject);
	const TSubclassOf<UGameplayEffect> Effect = Hit.DamageEffect ? Hit.DamageEffect : TSubclassOf<UGameplayEffect>(UDAGE_Damage::StaticClass());
	const FGameplayEffectSpecHandle Spec = SourceASC.MakeOutgoingSpec(Effect, Hit.Level, Context);
	if (Spec.IsValid())
	{
		// The guard and the critical window are already in this number; the effect adds crits, armour and reduction.
		Spec.Data->SetSetByCallerMagnitude(DAGameplayTags::Data_Damage, Defense.FinalHealthDamage);
		if (Hit.DamageType.IsSet())
		{
			Spec.Data->AddDynamicAssetTag(FDAWeaponRules::DamageTypeTag(Hit.DamageType.GetValue()));
		}
		SourceASC.ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), &TargetASC);
	}

	if (Defense.bPostureBroken)
	{
		return EDACombatHitOutcome::PostureBroken;
	}
	return Defense.bBlocked ? EDACombatHitOutcome::Blocked : EDACombatHitOutcome::Hit;
}

bool FDACombatHits::Landed(EDACombatHitOutcome Outcome)
{
	return Outcome == EDACombatHitOutcome::Hit || Outcome == EDACombatHitOutcome::Blocked || Outcome == EDACombatHitOutcome::PostureBroken;
}

void FDACombatHits::ServerTrainWeaponSkill(const AActor* Wielder, const AActor* Target, FName Activity)
{
	UDASkillComponent* Skills = Activity.IsNone() ? nullptr : UDASkillComponent::FindFor(Wielder);
	if (!Skills || !Target)
	{
		return;
	}
	// Use-based progression: hard targets teach more, trivial ones nothing; one target over and over teaches less.
	const UDASkillSubsystem* SkillServer = UDASkillSubsystem::GetServer(Wielder);
	const float Challenge = SkillServer ? SkillServer->GetTargetChallenge(Target) : -1.f;
	const FName SourceKey(*FString::Printf(TEXT("Target_%u"), Target->GetUniqueID()));
	Skills->ServerRecordUse(MakeArrayView(&Activity, 1), Challenge, 1.f, SourceKey);
}

EDACombatHitOutcome FDACombatHits::ServerApply(UAbilitySystemComponent& SourceASC, UAbilitySystemComponent& TargetASC, const FDACombatHit& Hit)
{
	const EDACombatHitOutcome Outcome = ResolveHit(SourceASC, TargetASC, Hit);
	UDACombatCueComponent::ServerReportHit(TargetASC, Outcome, Hit);
	return Outcome;
}
