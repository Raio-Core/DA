// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Abilities/DAGA_Heal.h"
#include "AbilitySystemComponent.h"
#include "Combat/DACombatTuning.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Dice/DADndWorldInteractions.h"
#include "Engine/World.h"
#include "Interaction/DAServerInteraction.h"
#include "TimerManager.h"

UDAGA_Heal::UDAGA_Heal()
{
	InputTag = DAGameplayTags::Input_Heal;
	SetAssetTags(FGameplayTagContainer(DAGameplayTags::Ability_Heal));
	ActivationOwnedTags.AddTag(DAGameplayTags::State_Healing);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Blocking);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Healing);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Lockout_Heal);
	StaminaCost = 0.f;
}

bool UDAGA_Heal::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const UDAAttributeSet* Attributes = ASC ? ASC->GetSet<UDAAttributeSet>() : nullptr;
	if (!Attributes)
	{
		return false;
	}
	return Attributes->GetHealth() > 0.f && Attributes->GetHealth() < Attributes->GetMaxHealth();
}

void UDAGA_Heal::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!ActorInfo || !ActorInfo->IsNetAuthority())
	{
		return;
	}

	const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	const UDAAttributeSet* Attributes = ASC ? ASC->GetSet<UDAAttributeSet>() : nullptr;
	UWorld* World = GetWorld();
	if (!Attributes || !World)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(CombatTuning);
	TotalHeal = RollTotalHeal(Tuning.BandageTotalHeal);
	if (TotalHeal <= 0.f)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	RemainingDuration = FMath::Max(0.5f, Tuning.BandageDurationSeconds);
	LastObservedHealth = Attributes->GetHealth();

	const float Interval = FMath::Max(0.1f, Tuning.BandageTickIntervalSeconds);
	World->GetTimerManager().SetTimer(HealTickTimer, this, &UDAGA_Heal::OnHealTick, Interval, true);
}

float UDAGA_Heal::RollTotalHeal(float BaseHeal)
{
	const FDAWorldDiceRules& Rules = FDAWorldDiceRules::Get();
	ADAPlayerState* Player = CurrentActorInfo ? Cast<ADAPlayerState>(CurrentActorInfo->OwnerActor.Get()) : nullptr;
	if (!Rules.bBandageRolls || !Player)
	{
		return BaseHeal;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	UDAInteractionComponent* Interaction = Player->GetInteractionComponent();
	if (Now - LastRollTime < Rules.BandageRollSeconds)
	{
		if (TotalHeal <= 0.f && Interaction)
		{
			Interaction->ServerNotify(NSLOCTEXT("DarkAge", "BandageSpoiled", "The bandage is spoiled. Give it a moment before you try again."), true);
		}
		return TotalHeal;
	}
	LastRollTime = Now;

	const FDAFieldTreatResult Treat = FDADndWorldLogic::TryFieldTreat(BaseHeal, FDASkillChecks::ModifierFor(*Player, TEXT("Skill_Herbalism")), Rules.BandageDC);
	FDASkillChecks::RecordTry(*Player, TEXT("Check.Medicine"), Rules.BandageDC, Treat.bSucceeded, TEXT("Bandage"));
	if (Interaction)
	{
		Interaction->ServerNotify(FDASkillChecks::DescribeRoll(NSLOCTEXT("DarkAge", "BandageCheck", "Bandaging"), Treat.Roll), !Treat.bSucceeded);
	}
	return Treat.HealAmount;
}

void UDAGA_Heal::OnHealTick()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	UDAAttributeSet* Attributes = ASC ? const_cast<UDAAttributeSet*>(ASC->GetSet<UDAAttributeSet>()) : nullptr;
	if (!ASC || !Attributes)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	// Taking damage or entering combat interrupts the bandage channel.
	const float CurrentHP = Attributes->GetHealth();
	if (CurrentHP < LastObservedHealth - KINDA_SMALL_NUMBER
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_Attacking)
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_Blocking)
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dodging)
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead)
		|| ASC->HasMatchingGameplayTag(DAGameplayTags::State_Downed))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(CombatTuning);
	const float Interval = FMath::Max(0.1f, Tuning.BandageTickIntervalSeconds);
	const float Duration = FMath::Max(0.5f, Tuning.BandageDurationSeconds);
	const float HealAmount = FDACombatRules::ComputeBandageTickHeal(
		CurrentHP, Attributes->GetMaxHealth(), TotalHeal, Duration, Interval);

	if (HealAmount > 0.f)
	{
		const float NewHP = CurrentHP + HealAmount;
		Attributes->SetHealth(NewHP);
		LastObservedHealth = NewHP;
	}

	RemainingDuration -= Interval;
	if (RemainingDuration <= KINDA_SMALL_NUMBER || Attributes->GetHealth() >= Attributes->GetMaxHealth())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UDAGA_Heal::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HealTickTimer);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
