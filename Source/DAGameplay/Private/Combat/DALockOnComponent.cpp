// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DALockOnComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Combat/DACombatTuning.h"
#include "DAGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

UDALockOnComponent::UDALockOnComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UDALockOnComponent::ToggleLockOn()
{
	if (GetLockedTarget())
	{
		ClearLockOn();
		return false;
	}
	AActor* Best = FindBestCandidate();
	LockedTarget = Best;
	return Best != nullptr;
}

void UDALockOnComponent::ClearLockOn()
{
	LockedTarget.Reset();
}

AActor* UDALockOnComponent::GetLockedTarget() const
{
	AActor* Target = LockedTarget.Get();
	return IsValidCombatTarget(Target, GetOwner()) ? Target : nullptr;
}

bool UDALockOnComponent::GetLockOnAimRotation(const FVector& ViewOrigin, FRotator& OutAimRotation)
{
	AActor* Target = GetLockedTarget();
	AActor* Owner = GetOwner();
	if (!Target || !Owner)
	{
		ClearLockOn();
		return false;
	}

	const float Dist = FVector::Dist(Owner->GetActorLocation(), Target->GetActorLocation());
	if (Dist > MaxLockOnRange * 1.25f)
	{
		ClearLockOn();
		return false;
	}

	const FVector TargetPoint = Target->GetActorLocation() + FVector(0.f, 0.f, 45.f);
	OutAimRotation = (TargetPoint - ViewOrigin).Rotation();
	return true;
}

bool UDALockOnComponent::IsValidCombatTarget(const AActor* Candidate, const AActor* Owner)
{
	if (!Candidate || Candidate == Owner)
	{
		return false;
	}
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<AActor*>(Candidate));
	return ASC && !ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead);
}

bool UDALockOnComponent::IsViewBlocked(const UWorld& World, const FVector& ViewLoc, const AActor& Owner, const AActor& Candidate)
{
	// Only walls, rocks and the ground count: another fighter standing in the way shouldn't stop you locking on.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DALockOnSight), /*bTraceComplex*/ false, &Owner);
	Params.AddIgnoredActor(&Candidate);
	const FVector TargetPoint = Candidate.GetActorLocation() + FVector(0.f, 0.f, 45.f);
	return World.LineTraceTestByObjectType(ViewLoc, TargetPoint, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
}

AActor* UDALockOnComponent::FindBestCandidate() const
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return nullptr;
	}

	FVector ViewLoc = Owner->GetActorLocation();
	FRotator ViewRot = Owner->GetActorRotation();
	Owner->GetActorEyesViewPoint(ViewLoc, ViewRot);
	const FVector ViewForward = ViewRot.Vector().GetSafeNormal();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(MaxHalfAngleDegrees));

	AActor* Best = nullptr;
	float BestScore = -1.f;
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* Candidate = *It;
		if (!IsValidCombatTarget(Candidate, Owner))
		{
			continue;
		}
		const FVector ToCandidate = Candidate->GetActorLocation() - ViewLoc;
		const float Dist = ToCandidate.Size();
		if (Dist <= KINDA_SMALL_NUMBER)
		{
			continue;
		}
		const float Dot = FVector::DotProduct(ViewForward, ToCandidate / Dist);
		const float Score = FDACombatRules::ScoreLockOnCandidate(Dist, Dot, MaxLockOnRange, MinDot);
		if (Score > BestScore && !IsViewBlocked(*World, ViewLoc, *Owner, *Candidate))
		{
			BestScore = Score;
			Best = Candidate;
		}
	}
	return Best;
}
