// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DACharacterMovementComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Combat/DACombatTuning.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "Dice/DADiceSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Items/DAWeaponTypes.h"
#include "Skills/DASkillComponent.h"

UDACharacterMovementComponent::UDACharacterMovementComponent()
{
	NavAgentProps.bCanCrouch = true;
	MaxWalkSpeedCrouched = 240.f;
	bCanWalkOffLedgesWhenCrouching = true;
	GroundFriction = 8.0f;
	BrakingDecelerationWalking = 2048.f;
	AirControl = 0.35f;
	RotationRate = FRotator(0.f, 540.f, 0.f);

	// Deep water (a physics volume with bWaterVolume, such as the starting town's river): slower than a walk, drifting to
	// a stop, floating up until the head is clear, with enough push to climb out over a bank or a jetty. The braking also
	// works against the rise, so it must stay well under what the buoyancy adds.
	NavAgentProps.bCanSwim = true;
	MaxSwimSpeed = 220.f;
	BrakingDecelerationSwimming = 100.f;
	Buoyancy = 1.3f;
	OutofWaterZ = 450.f;
}

float UDACharacterMovementComponent::ReadStamina() const
{
	if (const IAbilitySystemInterface* Owner = Cast<IAbilitySystemInterface>(CharacterOwner))
	{
		if (const UAbilitySystemComponent* ASC = Owner->GetAbilitySystemComponent())
		{
			if (const UDAAttributeSet* Set = ASC->GetSet<UDAAttributeSet>())
			{
				return Set->GetStamina();
			}
		}
	}
	return 0.f;
}

bool UDACharacterMovementComponent::IsSprintingNow() const
{
	return bWantsToSprint && bSprintActive && IsMovingOnGround() && Velocity.SizeSquared2D() > FMath::Square(MinSprintSpeed);
}

float UDACharacterMovementComponent::GetMaxSpeed() const
{
	float Speed = Super::GetMaxSpeed();
	if (const IAbilitySystemInterface* Owner = Cast<IAbilitySystemInterface>(CharacterOwner))
	{
		if (const UAbilitySystemComponent* ASC = Owner->GetAbilitySystemComponent())
		{
			FGameplayTagContainer OwnedTags;
			ASC->GetOwnedGameplayTags(OwnedTags);
			Speed *= FDACombatRules::GetArmourMoveSpeedMultiplier(FDAWeaponRules::ArmourFromTags(OwnedTags));
			if (const UDAAttributeSet* Attributes = ASC->GetSet<UDAAttributeSet>())
			{
				Speed *= Attributes->GetMoveSpeedScale();
			}
			const FDACombatTuningSettings& Tuning = FDACombatTuningSettings::Get();
			if (OwnedTags.HasTagExact(DAGameplayTags::State_Downed))
			{
				Speed *= Tuning.DownedMoveSpeedMultiplier;
			}
			else if (OwnedTags.HasTagExact(DAGameplayTags::State_PostureBroken))
			{
				Speed *= Tuning.PostureBrokenMoveSpeedMultiplier;
			}
			else if (OwnedTags.HasTagExact(DAGameplayTags::State_Staggered))
			{
				Speed *= Tuning.ParryStaggerMoveSpeedMultiplier;
			}
			else if (OwnedTags.HasTagExact(DAGameplayTags::State_GuardBroken))
			{
				Speed *= Tuning.GuardBreakMoveSpeedMultiplier;
			}
			else if (OwnedTags.HasTagExact(DAGameplayTags::State_Blocking))
			{
				Speed *= Tuning.BlockingMoveSpeedMultiplier;
			}
		}
	}
	return (MovementMode == MOVE_Walking && bWantsToSprint && bSprintActive) ? Speed * SprintSpeedMultiplier : Speed;
}

void UDACharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	if (bIsVaulting && CharacterOwner)
	{
		VaultElapsed += DeltaSeconds;
		const float Alpha = FMath::Clamp(VaultElapsed / FMath::Max(VaultDuration, 0.05f), 0.f, 1.f);
		const float OneMinus = 1.f - Alpha;
		const FVector Pos = (OneMinus * OneMinus) * VaultStartPos
			+ (2.f * OneMinus * Alpha) * VaultApexPos
			+ (Alpha * Alpha) * VaultEndPos;
		CharacterOwner->SetActorLocation(Pos, false, nullptr, ETeleportType::TeleportPhysics);
		Velocity = VaultExitForward * 240.f;

		if (Alpha >= 1.f)
		{
			bIsVaulting = false;
			SetMovementMode(MOVE_Walking);
		}
		return;
	}

	if (!bWantsToSprint)
	{
		bSprintActive = false;
		return;
	}
	const float Stamina = ReadStamina();
	if (!bSprintActive)
	{
		bSprintActive = Stamina >= MinStaminaToStartSprint;
	}
	else if (Stamina <= 0.f)
	{
		// Out of breath: the sprint ends and has to be pressed again.
		bSprintActive = false;
		bWantsToSprint = false;
	}
}

void UDACharacterMovementComponent::BeginDodgeTurn(float RollYaw, float Seconds, EDADodgeFacing AfterRoll)
{
	if (const UWorld* World = GetWorld(); World && UpdatedComponent)
	{
		FacingAfterDodge = AfterRoll;
		DodgeTurn.Start(World->GetTimeSeconds(), static_cast<float>(UpdatedComponent->GetComponentRotation().Yaw), RollYaw, Seconds);
	}
}

void UDACharacterMovementComponent::EndDodgeTurn()
{
	if (!DodgeTurn.IsActive())
	{
		return;
	}
	const UWorld* World = GetWorld();
	// A body that follows the view has to end up facing it, or attacks would miss what the player aims at.
	const bool bFollowsView = CharacterOwner && CharacterOwner->bUseControllerRotationYaw;
	if (!World || !UpdatedComponent || (!bFollowsView && FacingAfterDodge != EDADodgeFacing::RestoreFacing))
	{
		DodgeTurn.Stop();
		return;
	}
	DodgeTurn.TurnBack(World->GetTimeSeconds(), static_cast<float>(UpdatedComponent->GetComponentRotation().Yaw),
		bFollowsView ? static_cast<float>(CharacterOwner->GetControlRotation().Yaw) : DodgeTurn.GetOriginalYaw());
}

void UDACharacterMovementComponent::PhysicsRotation(float DeltaTime)
{
	const UWorld* World = GetWorld();
	if (!DodgeTurn.IsActive() || !World || !UpdatedComponent || !CharacterOwner)
	{
		Super::PhysicsRotation(DeltaTime);
		return;
	}
	if (DodgeTurn.IsTurningBack())
	{
		if (CharacterOwner->bUseControllerRotationYaw)
		{
			DodgeTurn.SetTargetYaw(static_cast<float>(CharacterOwner->GetControlRotation().Yaw));
		}
		else if (!Acceleration.IsNearlyZero())
		{
			// Already walking off: movement turns the body from here.
			DodgeTurn.Stop();
			Super::PhysicsRotation(DeltaTime);
			return;
		}
	}

	const double Now = World->GetTimeSeconds();
	FRotator Rotation = UpdatedComponent->GetComponentRotation();
	Rotation.Yaw = DodgeTurn.GetYaw(Now);
	MoveUpdatedComponent(FVector::ZeroVector, Rotation, /*bSweep*/ false);
	if (DodgeTurn.IsFinished(Now))
	{
		DodgeTurn.Stop();
	}
}

bool UDACharacterMovementComponent::TryVaultOrMantle()
{
	if (bIsVaulting || !CharacterOwner || !GetWorld())
	{
		return false;
	}

	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	if (!Capsule)
	{
		return false;
	}

	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const FVector ActorLoc = CharacterOwner->GetActorLocation();
	const float BottomZ = ActorLoc.Z - HalfHeight;
	const FVector Forward = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
	if (Forward.IsNearlyZero())
	{
		return false;
	}

	UDASkillComponent* SkillComp = UDASkillComponent::FindFor(CharacterOwner);
	// The effective level: skills are uncapped, but reach must not outgrow the walls the levels are built with.
	const float AcrobaticsLevel = SkillComp ? SkillComp->GetEffectiveSkillLevel(FName(TEXT("Skill_Acrobatics"))) : 1.f;
	const float MaxMantleHeight = BaseMaxMantleHeight + AcrobaticsLevel * FDASkillLogic::ClimbReachPerLevel;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DAVaultTrace), false, CharacterOwner);
	const FVector TraceStart = FVector(ActorLoc.X, ActorLoc.Y, BottomZ + MinVaultHeight + 15.f);
	const FVector TraceEnd = TraceStart + Forward * VaultTraceDistance;

	FHitResult ForwardHit;
	if (!GetWorld()->LineTraceSingleByChannel(ForwardHit, TraceStart, TraceEnd, ECC_Visibility, Params))
	{
		return false;
	}

	// Trace down from above the obstacle to find its top surface.
	const FVector DownStart(ForwardHit.ImpactPoint.X + Forward.X * 28.f,
		ForwardHit.ImpactPoint.Y + Forward.Y * 28.f,
		BottomZ + MaxMantleHeight + 25.f);
	const FVector DownEnd(DownStart.X, DownStart.Y, BottomZ + MinVaultHeight - 10.f);
	FHitResult TopHit;
	if (!GetWorld()->LineTraceSingleByChannel(TopHit, DownStart, DownEnd, ECC_Visibility, Params))
	{
		return false;
	}

	const float ObstacleHeight = TopHit.ImpactPoint.Z - BottomZ;
	if (ObstacleHeight < MinVaultHeight || ObstacleHeight > MaxMantleHeight)
	{
		return false;
	}

	// Check if thin enough to vault cleanly to the far side; otherwise mantle onto the top.
	bool bIsVaultOver = false;
	FVector EndPos = FVector(TopHit.ImpactPoint.X, TopHit.ImpactPoint.Y, TopHit.ImpactPoint.Z + HalfHeight + 4.f);
	const FVector FarStart = TopHit.ImpactPoint + Forward * 75.f + FVector(0.f, 0.f, 30.f);
	const FVector FarEnd = FarStart - FVector(0.f, 0.f, ObstacleHeight + 60.f);
	FHitResult FarHit;
	if (GetWorld()->LineTraceSingleByChannel(FarHit, FarStart, FarEnd, ECC_Visibility, Params))
	{
		if (FarHit.ImpactPoint.Z < TopHit.ImpactPoint.Z - 25.f)
		{
			bIsVaultOver = true;
			EndPos = FarHit.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 4.f);
		}
	}

	// Check standing clearance at the destination.
	const FCollisionShape CapsuleShape = FCollisionShape::MakeCapsule(Radius * 0.9f, HalfHeight * 0.9f);
	if (GetWorld()->OverlapBlockingTestByChannel(EndPos, FQuat::Identity, ECC_Pawn, CapsuleShape, Params))
	{
		return false;
	}

	float Duration = FMath::Max(0.18f, BaseVaultDuration - AcrobaticsLevel * 0.0014f);
	if (UDADiceSubsystem* Dice = UDADiceSubsystem::Get(CharacterOwner))
	{
		if (Dice->IsDnDRollsEnabled())
		{
			const int32 DC = 8 + FMath::RoundToInt(ObstacleHeight / 20.f);
			const int32 Mod = FMath::RoundToInt(AcrobaticsLevel / 10.f);
			const FDADiceRollResult Roll = Dice->PerformSkillCheck(TEXT("Acrobatics"), Mod, DC);
			if (Roll.bCriticalSuccess)
			{
				Duration *= 0.7f;
			}
			else if (Roll.bCriticalFailure)
			{
				Duration *= 1.35f;
			}
		}
	}

	bIsVaulting = true;
	VaultElapsed = 0.f;
	VaultDuration = Duration;
	VaultStartPos = ActorLoc;
	VaultEndPos = EndPos;
	VaultApexPos = FVector((ActorLoc.X + EndPos.X) * 0.5f, (ActorLoc.Y + EndPos.Y) * 0.5f,
		TopHit.ImpactPoint.Z + HalfHeight + 14.f);
	VaultExitForward = Forward;
	SetMovementMode(MOVE_Flying);

	if (UAnimMontage* ChosenMontage = bIsVaultOver ? VaultMontage.Get() : MantleMontage.Get())
	{
		if (const USkeletalMeshComponent* MeshComp = CharacterOwner->GetMesh())
		{
			if (UAnimInstance* AnimInst = MeshComp->GetAnimInstance())
			{
				const float PlayRate = ChosenMontage->GetPlayLength() > 0.f
					? FMath::Clamp(ChosenMontage->GetPlayLength() / FMath::Max(Duration, 0.05f), 0.5f, 2.5f)
					: 1.f;
				AnimInst->Montage_Play(ChosenMontage, PlayRate);
			}
		}
	}
	OnVaultStarted.Broadcast(bIsVaultOver, Duration);

	if (SkillComp && CharacterOwner->HasAuthority())
	{
		const FName Activity = bIsVaultOver ? FName(TEXT("Movement.Vault")) : FName(TEXT("Movement.Mantle"));
		const float Challenge = FDASkillLogic::ClimbChallenge(ObstacleHeight, BaseMaxMantleHeight, bIsVaultOver ? 15.f : 25.f);
		SkillComp->ServerRecordUse({Activity}, Challenge, 1.f, NAME_None);
	}
	return true;
}

void UDACharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
}

FNetworkPredictionData_Client* UDACharacterMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		UDACharacterMovementComponent* Mutable = const_cast<UDACharacterMovementComponent*>(this);
		Mutable->ClientPredictionData = new FNetworkPredictionData_Client_DA(*this);
	}
	return ClientPredictionData;
}

void FSavedMove_DA::Clear()
{
	Super::Clear();
	bSavedWantsToSprint = false;
}

uint8 FSavedMove_DA::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();
	if (bSavedWantsToSprint)
	{
		Result |= FLAG_Custom_0;
	}
	return Result;
}

bool FSavedMove_DA::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_DA* Other = static_cast<const FSavedMove_DA*>(NewMove.Get());
	if (bSavedWantsToSprint != Other->bSavedWantsToSprint)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FSavedMove_DA::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const UDACharacterMovementComponent* Movement = Cast<UDACharacterMovementComponent>(C->GetCharacterMovement()))
	{
		bSavedWantsToSprint = Movement->WantsToSprint();
	}
}

void FSavedMove_DA::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (UDACharacterMovementComponent* Movement = Cast<UDACharacterMovementComponent>(C->GetCharacterMovement()))
	{
		Movement->SetWantsToSprint(bSavedWantsToSprint);
	}
}
