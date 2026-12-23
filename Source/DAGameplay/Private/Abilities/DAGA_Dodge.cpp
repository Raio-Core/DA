// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Abilities/DAGA_Dodge.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Animation/AnimMontage.h"
#include "Combat/DACombatTuning.h"
#include "Combat/DADodgeTurn.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplay.h"
#include "DAGameplayTags.h"
#include "Effects/DAGameplayEffects.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Items/DAWeaponTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Stamina/DAStaminaRules.h"

UDAGA_Dodge::UDAGA_Dodge()
{
	InputTag = DAGameplayTags::Input_Dodge;
	SetAssetTags(FGameplayTagContainer(DAGameplayTags::Ability_Dodge));
	ActivationOwnedTags.AddTag(DAGameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(DAGameplayTags::State_Lockout_Dodge);
	CancelAbilitiesWithTag.AddTag(DAGameplayTags::Ability_Melee_Light);
	CancelAbilitiesWithTag.AddTag(DAGameplayTags::Ability_Block);
	StaminaCost = FDACombatTuningSettings().DodgeStaminaCost; // Shown until the first dodge sets the real one.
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
	return FDACombatTuningSettings::Get(CombatTuning).bDodgeInAir || !Movement->IsFalling();
}

FDADodgePlan UDAGA_Dodge::MakePlan(const FGameplayAbilityActorInfo* ActorInfo) const
{
	FGameplayTagContainer OwnedTags;
	if (const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
	{
		ASC->GetOwnedGameplayTags(OwnedTags);
	}
	return FDACombatRules::ComputeDodge(FDAWeaponRules::ArmourFromTags(OwnedTags), FDACombatTuningSettings::Get(CombatTuning));
}

bool UDAGA_Dodge::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (CostGameplayEffectClass != UDAGE_StaminaCost::StaticClass())
	{
		return Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags); // A Blueprint charges something else.
	}
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const UDAAttributeSet* Attributes = ASC ? ASC->GetSet<UDAAttributeSet>() : nullptr;
	return Attributes && DAStaminaRules::CanAfford(Attributes->GetStamina(), MakePlan(ActorInfo).StaminaCost);
}

bool UDAGA_Dodge::CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCooldown(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}
	const bool bJudgingRemotePlayer = ActorInfo && ActorInfo->IsNetAuthority() && !ActorInfo->IsLocallyControlled();
	const float Grace = bJudgingRemotePlayer ? FMath::Max(0.f, FDACombatTuningSettings::Get(CombatTuning).DodgeCooldownLagGraceSeconds) : 0.f;
	return GetDodgeCooldownRemaining() <= Grace;
}

float UDAGA_Dodge::GetDodgeCooldownRemaining() const
{
	const UWorld* World = GetWorld();
	return World ? FDACombatRules::ComputeCooldownRemaining(World->GetTimeSeconds(), LastDodgeTime, LastCooldownSeconds) : 0.f;
}

void UDAGA_Dodge::PlayDodgeSound(const AActor* Dodger) const
{
	if (!Dodger || Dodger->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (USoundBase* Sound = FDACombatTuningSettings::Get(CombatTuning).DodgeSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(Dodger, Sound, Dodger->GetActorLocation());
	}
}

void UDAGA_Dodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get(CombatTuning);
	const FDADodgePlan Plan = MakePlan(ActorInfo);
	StaminaCost = Plan.StaminaCost;

	// Commit pays the stamina cost; with too little Stamina, or too soon after the last one, the dodge does nothing.
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (const UWorld* World = GetWorld())
	{
		LastDodgeTime = World->GetTimeSeconds();
		LastCooldownSeconds = Plan.CooldownSeconds;
	}

	const UCharacterMovementComponent* Movement = Cast<UCharacterMovementComponent>(ActorInfo->MovementComponent.Get());
	const AActor* Avatar = ActorInfo->AvatarActor.Get();
	const FVector Direction = ResolveDodgeDirection(
		Movement ? Movement->GetCurrentAcceleration() : FVector::ZeroVector,
		Avatar ? Avatar->GetActorForwardVector() : FVector::ForwardVector);

	if (UAbilityTask_ApplyRootMotionConstantForce* DashTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("DADodge"), Direction, Plan.Distance / Plan.DurationSeconds, Plan.DurationSeconds,
		/*bIsAdditive*/ false, /*StrengthOverTime*/ nullptr, ERootMotionFinishVelocityMode::ClampVelocity,
		/*SetVelocityOnFinish*/ FVector::ZeroVector, Tuning.DodgeExitSpeed, /*bEnableGravity*/ true))
	{
		DashTask->ReadyForActivation();
	}

	if (IDADodgeTurner* Turner = Tuning.DodgeFacing != EDADodgeFacing::NoTurn ? Cast<IDADodgeTurner>(ActorInfo->AvatarActor.Get()) : nullptr)
	{
		Turner->BeginDodgeTurn(Direction, Tuning);
		bTurnedIntoRoll = true;
	}

	if (UAnimMontage* DodgeMontage = Tuning.DodgeMontage.LoadSynchronous())
	{
		const float Length = DodgeMontage->GetPlayLength();
		const float Rate = Tuning.bFitDodgeMontageToRoll && Length > 0.f ? Length / Plan.DurationSeconds : 1.f;
		if (UAbilityTask_PlayMontageAndWait* MontageTask =
			UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, DodgeMontage, Rate))
		{
			MontageTask->ReadyForActivation();
		}
	}

	// Whoever dodges hears it at once; the server tells everyone else.
	if (ActorInfo->IsLocallyControlled())
	{
		PlayDodgeSound(Avatar);
	}
	if (UDAAbilitySystemComponent* ASC = HasAuthority(&ActivationInfo) ? Cast<UDAAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr)
	{
		ASC->MulticastDodged(GetClass());
	}

	if (Plan.HasInvulnerability())
	{
		if (Plan.InvulnerabilityStart <= 0.f)
		{
			OnInvulnerabilityStart();
		}
		else if (UAbilityTask_WaitDelay* StartTask = UAbilityTask_WaitDelay::WaitDelay(this, Plan.InvulnerabilityStart))
		{
			StartTask->OnFinish.AddDynamic(this, &UDAGA_Dodge::OnInvulnerabilityStart);
			StartTask->ReadyForActivation();
		}
		if (Plan.InvulnerabilityEnd < Plan.DurationSeconds) // Otherwise EndAbility closes it.
		{
			if (UAbilityTask_WaitDelay* EndTask = UAbilityTask_WaitDelay::WaitDelay(this, Plan.InvulnerabilityEnd))
			{
				EndTask->OnFinish.AddDynamic(this, &UDAGA_Dodge::OnInvulnerabilityEnd);
				EndTask->ReadyForActivation();
			}
		}
	}

	if (UAbilityTask_WaitDelay* FinishTask = UAbilityTask_WaitDelay::WaitDelay(this, Plan.DurationSeconds))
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
	if (bTurnedIntoRoll)
	{
		bTurnedIntoRoll = false;
		if (IDADodgeTurner* Turner = ActorInfo ? Cast<IDADodgeTurner>(ActorInfo->AvatarActor.Get()) : nullptr)
		{
			Turner->EndDodgeTurn(bWasCancelled);
		}
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
