// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DACombatHit.h"
#include "AbilitySystemComponent.h"
#include "Combat/DACombatFeedback.h"
#include "Combat/DACombatCues.h"
#include "Combat/DACombatRecorderSubsystem.h"
#include "Combat/DACombatTuning.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayEffectContext.h"
#include "DAGameplayTags.h"
#include "Effects/DAGameplayEffects.h"
#include "GameFramework/Actor.h"
#include "Items/DAEquipmentComponent.h"
#include "Parties/DAPartySubsystem.h"
#include "Season/DASeasonSubsystem.h"
#include "Skills/DASkillComponent.h"
#include "Skills/DASkillSubsystem.h"

EDACombatHitOutcome FDACombatHits::Resolve(UAbilitySystemComponent& SourceASC, UAbilitySystemComponent& TargetASC, const FDACombatHit& Hit, FDealt& OutDealt)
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

	// TODO(AntiCheat): UDAAntiCheatSubsystem::ValidateHit when the attacker is a player, before anything is spent or
	// broken. FDACombatHit needs the weapon first. A Reject returns NoTarget.
	const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(Hit.Tuning);
	if (bDowned)
	{
		// No damage effect runs here, so ask the season's zone rules directly: where players can't hurt each other, no executions.
		UDAAbilitySystemComponent* Victim = Cast<UDAAbilitySystemComponent>(&TargetASC);
		if (!Victim || !Tuning.bHeavyAttackExecutes || UDASeasonSubsystem::GetPvPDamageMultiplier(Attacker, Target) <= 0.f)
		{
			return EDACombatHitOutcome::NoTarget;
		}
		// TODO(Permadeath): the one hit that kills outright; any other only downs a player. The ward is asked in
		// ADACharacterBase::Die, which this leads to, because bleeding out and falls end there without passing through here.
		Victim->OnExecuted.Broadcast(Attacker);
		return EDACombatHitOutcome::Executed;
	}

	const UDAAttributeSet* TargetAttributes = TargetASC.GetSet<UDAAttributeSet>();
	const bool bGuardFacesHit = FDACombatRules::IsInGuardArc(
		Target->GetActorLocation(), Target->GetActorForwardVector(), Hit.Origin, Tuning.GuardArcDegrees);

	UDAAbilitySystemComponent* Defender = Cast<UDAAbilitySystemComponent>(&TargetASC);
	const bool bRiposte = Hit.bMelee && Defender && Defender->IsOpenToRiposte(Attacker, Tuning.bRiposteOnlyByParrier);

	const bool bBlocking = bGuardFacesHit && TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_Blocking);
	const AActor* TargetOwner = TargetASC.GetOwnerActor(); // The player state for players: that is where gear lives.
	UDAEquipmentComponent* Gear = bBlocking && TargetOwner ? TargetOwner->FindComponentByClass<UDAEquipmentComponent>() : nullptr;
	const int32 ShieldSlot = Gear ? Gear->GetShieldSlot() : INDEX_NONE;
	FDAShieldState Shield;
	if (ShieldSlot != INDEX_NONE)
	{
		Shield.bCarried = true;
		Shield.bIndestructible = Gear->GetSlotMaxDurability(ShieldSlot) <= 0;
		Shield.Durability = Gear->GetSlotDurability(ShieldSlot);
		Shield.WearFromHit = FDACombatRules::ComputeShieldWear(Hit.WeaponKind, Hit.bHeavy, Tuning);
	}

	const FDADefenseResolution Defense = FDACombatRules::ResolveDefense(
		Hit.Damage,
		/*bDefenderInvulnerable*/ false,
		bGuardFacesHit && TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_Parrying),
		bBlocking,
		Hit.bHeavy,
		TargetAttributes ? TargetAttributes->GetPosture() : 0.f,
		TargetAttributes ? TargetAttributes->GetStamina() : 0.f,
		Tuning,
		TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_PostureBroken),
		bRiposte,
		Shield);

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

	if (Gear && Defense.ShieldWear > 0)
	{
		Gear->ApplySlotWear(ShieldSlot, Defense.ShieldWear);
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
			Defender->ServerBreakPosture(Attacker);
		}
		else if (Defense.DefenderPostureDamage > 0.f)
		{
			Defender->ServerDamagePosture(Defense.DefenderPostureDamage, Attacker);
		}
		if (Defense.bGuardBroken)
		{
			Defender->ServerBreakGuard(Tuning);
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
			if (Hit.MinorDamageShare > 0.f)
			{
				// The primary type is a tag; the minor type travels as a magnitude under its tag, which is its share.
				Spec.Data->SetSetByCallerMagnitude(FDAWeaponRules::DamageTypeTag(Hit.MinorDamageType), Hit.MinorDamageShare);
			}
		}
		// Listen for what gets through armour and the rest: health alone would hide shields and overkill.
		const AActor* Victim = TargetASC.GetOwnerActor();
		const FDelegateHandle Listener = UDAAttributeSet::OnAnyDamageTakenNative.AddLambda([Victim, &OutDealt](AActor* Hurt, AActor*, float Damage)
		{
			OutDealt.Damage += Hurt == Victim ? Damage : 0.f;
		});
		SourceASC.ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), &TargetASC);
		UDAAttributeSet::OnAnyDamageTakenNative.Remove(Listener);
		const FDAGameplayEffectContext* Result = FDAGameplayEffectContext::Get(Spec.Data->GetContext());
		OutDealt.bCritical = Result && Result->IsCriticalHit();
		OutDealt.CriticalMultiplier = Result ? Result->GetCriticalMultiplier() : 1.f;
		OutDealt.Maths = Result ? Result->GetBreakdown() : FDADamageBreakdown();
		OutDealt.Maths.Stance = Hit.Damage > 0.f ? Defense.FinalHealthDamage / Hit.Damage : 1.f;
	}

	if (Defense.bPostureBroken)
	{
		return EDACombatHitOutcome::PostureBroken;
	}
	if (Defense.bGuardBroken)
	{
		return EDACombatHitOutcome::GuardBroken;
	}
	return Defense.bBlocked ? EDACombatHitOutcome::Blocked : EDACombatHitOutcome::Hit;
}

bool FDACombatHits::Landed(EDACombatHitOutcome Outcome)
{
	return Outcome == EDACombatHitOutcome::Hit || Outcome == EDACombatHitOutcome::Blocked
		|| Outcome == EDACombatHitOutcome::GuardBroken || Outcome == EDACombatHitOutcome::PostureBroken;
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
	FDealt Dealt;
	const FDAFighterVitals Before = FDAFighterVitals::Read(TargetASC);
	const EDACombatHitOutcome Outcome = Resolve(SourceASC, TargetASC, Hit, Dealt);
	FDACombatFeedback::ServerSendHit(SourceASC, TargetASC, Hit, Outcome, Dealt.Damage, Dealt.bCritical, Dealt.CriticalMultiplier);
	UDACombatCueComponent::ServerReportHit(TargetASC, Outcome, Hit);
	Dealt.Maths.Base = Hit.Damage;
	UDACombatRecorderSubsystem::ServerReportHit(SourceASC, TargetASC, Hit, Outcome, Before, Dealt.Damage, Dealt.bCritical, Dealt.Maths);
	return Outcome;
}
