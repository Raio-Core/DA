// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DACharacterMovementComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystemComponent.h"
#include "Combat/DACombatTuning.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "GameFramework/Character.h"
#include "Items/DAWeaponTypes.h"

UDACharacterMovementComponent::UDACharacterMovementComponent()
{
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
			if (OwnedTags.HasTagExact(DAGameplayTags::State_Downed))
			{
				Speed *= 0.35f;
			}
			else if (OwnedTags.HasTagExact(DAGameplayTags::State_Blocking))
			{
				Speed *= 0.55f;
			}
		}
	}
	return (MovementMode == MOVE_Walking && bWantsToSprint && bSprintActive) ? Speed * SprintSpeedMultiplier : Speed;
}

void UDACharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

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
