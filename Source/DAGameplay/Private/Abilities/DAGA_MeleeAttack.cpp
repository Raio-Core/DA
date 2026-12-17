// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Abilities/DAGA_MeleeAttack.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Animation/AnimMontage.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "Effects/DAGameplayEffects.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

UDAGA_MeleeAttack::UDAGA_MeleeAttack()
{
	InputTag = DAGameplayTags::Input_Melee_Light;
	SetAssetTags(FGameplayTagContainer(DAGameplayTags::Ability_Melee_Light));
	ActivationOwnedTags.AddTag(DAGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Dodging);
	StaminaCost = 10.f;
	DamageEffect = UDAGE_Damage::StaticClass();
	Montage = TSoftObjectPtr<UAnimMontage>(FSoftObjectPath(TEXT("/Game/Variant_Combat/Anims/AM_ComboAttack.AM_ComboAttack")));
}

void UDAGA_MeleeAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Commit pays the stamina cost; it fails cleanly (nothing spent, no swing) if Stamina is too low.
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (UAnimMontage* SwingMontage = Montage.LoadSynchronous())
	{
		if (UAbilityTask_PlayMontageAndWait* MontageTask =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, SwingMontage))
		{
			MontageTask->ReadyForActivation();
		}
	}

	if (UAbilityTask_WaitDelay* HitTask = UAbilityTask_WaitDelay::WaitDelay(this, HitDelay))
	{
		HitTask->OnFinish.AddDynamic(this, &UDAGA_MeleeAttack::OnHitFrame);
		HitTask->ReadyForActivation();
	}
	if (UAbilityTask_WaitDelay* EndTask = UAbilityTask_WaitDelay::WaitDelay(this, SwingDuration))
	{
		EndTask->OnFinish.AddDynamic(this, &UDAGA_MeleeAttack::OnSwingFinished);
		EndTask->ReadyForActivation();
	}
}

void UDAGA_MeleeAttack::OnHitFrame()
{
	// Hit detection and damage are server-only; clients never decide who was hit.
	if (HasAuthority(&CurrentActivationInfo))
	{
		ServerSweepAndApplyDamage();
	}
}

void UDAGA_MeleeAttack::OnSwingFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UDAGA_MeleeAttack::ServerSweepAndApplyDamage()
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!Avatar || !SourceASC || !DamageEffect)
	{
		return;
	}

	const FVector Forward = Avatar->GetActorForwardVector();
	const FVector Start = Avatar->GetActorLocation() + Forward * Radius;
	const FVector End = Avatar->GetActorLocation() + Forward * Range;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DAMeleeSweep), false, Avatar);
	TArray<FHitResult> Hits;
	Avatar->GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Params);

	TSet<AActor*> AlreadyHit;
	int32 NumDamaged = 0;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (!Target || Target == Avatar || AlreadyHit.Contains(Target))
		{
			continue;
		}
		AlreadyHit.Add(Target);

		UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
		if (!TargetASC || TargetASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead))
		{
			continue;
		}

		FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
		Context.AddHitResult(Hit);
		Context.AddSourceObject(this);
		FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(DamageEffect, GetAbilityLevel(), Context);
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(DAGameplayTags::Data_Damage, BaseDamage);
			SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetASC);
			++NumDamaged;
		}
	}

	UE_LOG(LogDAGameplay, Log, TEXT("%s melee sweep: %d hit(s), %d damaged"), *Avatar->GetName(), AlreadyHit.Num(), NumDamaged);
}
