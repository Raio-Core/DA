// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Abilities/DAGA_Dodge.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Animation/AnimMontage.h"
#include "Combat/DACombatTuning.h"
#include "DAAbilitySystemComponent.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "GameFramework/Actor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Items/DAWeaponTypes.h"

UDAGA_Dodge::UDAGA_Dodge()
{
	InputTag = DAGameplayTags::Input_Dodge;
	SetAssetTags(FGameplayTagContainer(DAGameplayTags::Ability_Dodge));
	ActivationOwnedTags.AddTag(DAGameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Lockout_Dodge);
	CancelAbilitiesWithTag.AddTag(DAGameplayTags::Ability_Melee_Light);
	CancelAbilitiesWithTag.AddTag(DAGameplayTags::Ability_Block);
	StaminaCost = 20.f;
}

FVector UDAGA_Dodge::ResolveDodgeDirection(const FVector& Acceleration, const FVector& Forward)
{
	const FVector Input = FVector(Acceleration.X, Acceleration.Y, 0.f).GetSafeNormal();
	if (!Input.IsNearlyZero())
	{
		return Input;
	}
	const FVector Back = -FVector(Forward.X, Forward.Y, 0.f).GetSafeNormal();
	return Back.IsNearlyZero() ? FVector(-1.f, 0.f, 0.f) : Back;
}

bool UDAGA_Dodge::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const UCharacterMovementComponent* Movement = ActorInfo ? Cast<UCharacterMovementComponent>(ActorInfo->MovementComponent.Get()) : nullptr;
	if (!Movement)
	{
		return false; // Root motion dashes need a character.
	}
	return bAllowInAir || !Movement->IsFalling();
}

void UDAGA_Dodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const UDAGA_Dodge* Defaults = GetClass()->GetDefaultObject<UDAGA_Dodge>();
	float ScaledCost = Defaults ? Defaults->GetStaminaCost() : StaminaCost;
	if (const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
	{
		FGameplayTagContainer OwnedTags;
		ASC->GetOwnedGameplayTags(OwnedTags);
		ScaledCost *= FDACombatRules::GetArmourDodgeStaminaMultiplier(FDAWeaponRules::ArmourFromTags(OwnedTags));
	}
	StaminaCost = ScaledCost;

	// Commit pays the stamina cost; with too little Stamina the dodge does nothing.
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const UCharacterMovementComponent* Movement = Cast<UCharacterMovementComponent>(ActorInfo->MovementComponent.Get());
	const AActor* Avatar = ActorInfo->AvatarActor.Get();
	const FVector Direction = ResolveDodgeDirection(
		Movement ? Movement->GetCurrentAcceleration() : FVector::ZeroVector,
		Avatar ? Avatar->GetActorForwardVector() : FVector::ForwardVector);

	const float DashDuration = FMath::Max(Duration, 0.05f);
	if (UAbilityTask_ApplyRootMotionConstantForce* DashTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("DADodge"), Direction, Distance / DashDuration, DashDuration,
		/*bIsAdditive*/ false, /*StrengthOverTime*/ nullptr, ERootMotionFinishVelocityMode::ClampVelocity,
		/*SetVelocityOnFinish*/ FVector::ZeroVector, ExitSpeed, /*bEnableGravity*/ true))
	{
		DashTask->ReadyForActivation();
	}

	if (UAnimMontage* DodgeMontage = Montage.LoadSynchronous())
	{
		if (UAbilityTask_PlayMontageAndWait* MontageTask =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, DodgeMontage))
		{
			MontageTask->ReadyForActivation();
		}
	}

	if (InvulnerabilityDuration > 0.f && InvulnerabilityStart < DashDuration)
	{
		if (InvulnerabilityStart <= 0.f)
		{
			OnInvulnerabilityStart();
		}
		else if (UAbilityTask_WaitDelay* StartTask = UAbilityTask_WaitDelay::WaitDelay(this, InvulnerabilityStart))
		{
			StartTask->OnFinish.AddDynamic(this, &UDAGA_Dodge::OnInvulnerabilityStart);
			StartTask->ReadyForActivation();
		}
		const float WindowEnd = InvulnerabilityStart + InvulnerabilityDuration;
		if (WindowEnd < DashDuration)
		{
			if (UAbilityTask_WaitDelay* EndTask = UAbilityTask_WaitDelay::WaitDelay(this, WindowEnd))
			{
				EndTask->OnFinish.AddDynamic(this, &UDAGA_Dodge::OnInvulnerabilityEnd);
				EndTask->ReadyForActivation();
			}
		}
	}

	if (UAbilityTask_WaitDelay* FinishTask = UAbilityTask_WaitDelay::WaitDelay(this, DashDuration))
	{
		FinishTask->OnFinish.AddDynamic(this, &UDAGA_Dodge::OnDodgeFinished);
		FinishTask->ReadyForActivation();
	}
}

void UDAGA_Dodge::OnInvulnerabilityStart()
{
	SetInvulnerable(true);
}

void UDAGA_Dodge::OnInvulnerabilityEnd()
{
	SetInvulnerable(false);
}

void UDAGA_Dodge::OnDodgeFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	if (UDAAbilitySystemComponent* ASC = IsLocallyControlled() ? Cast<UDAAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()) : nullptr)
	{
		ASC->RetryRefusedInput(DAGameplayTags::Input_Block);
	}
}

void UDAGA_Dodge::SetInvulnerable(bool bInvulnerable)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC || bInvulnerableApplied == bInvulnerable)
	{
		return;
	}
	// Loose tag on whichever machine runs the ability. The owning client's copy is cosmetic
	// (UI, effects); damage is only ever decided on the server.
	if (bInvulnerable)
	{
		ASC->AddLooseGameplayTag(DAGameplayTags::State_Invulnerable);
	}
	else
	{
		ASC->RemoveLooseGameplayTag(DAGameplayTags::State_Invulnerable);
	}
	bInvulnerableApplied = bInvulnerable;
}

void UDAGA_Dodge::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Cancelled, interrupted or finished: the i-frames never outlive the dodge.
	SetInvulnerable(false);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
