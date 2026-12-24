// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DALockOnComponent.generated.h"

class UWorld;

/**
 * Soft-target / lock-on tracker for first and third person combat (Stage 1 Combat).
 * Selects the highest-scoring living actor with an AbilitySystemComponent inside the camera cone
 * and clears automatically if the target dies or moves out of range.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDALockOnComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDALockOnComponent();

	UFUNCTION(BlueprintCallable, Category = "Combat|LockOn")
	bool ToggleLockOn();

	UFUNCTION(BlueprintCallable, Category = "Combat|LockOn")
	void ClearLockOn();

	UFUNCTION(BlueprintPure, Category = "Combat|LockOn")
	AActor* GetLockedTarget() const;

	UFUNCTION(BlueprintPure, Category = "Combat|LockOn")
	bool IsLockedOn() const { return GetLockedTarget() != nullptr; }

	/** Validates the current target (clears if dead or out of tether range) and returns the aim direction from ViewOrigin. */
	bool GetLockOnAimRotation(const FVector& ViewOrigin, FRotator& OutAimRotation);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|LockOn", meta = (ClampMin = "200.0", Units = "cm"))
	float MaxLockOnRange = 1800.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|LockOn", meta = (ClampMin = "5.0", ClampMax = "90.0"))
	float MaxHalfAngleDegrees = 45.f;

	/** Speed at which the player camera smoothly tracks the locked target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|LockOn", meta = (ClampMin = "1.0"))
	float TrackingInterpSpeed = 10.f;

private:
	AActor* FindBestCandidate() const;
	static bool IsValidCombatTarget(const AActor* Candidate, const AActor* Owner);
	/** True when a wall, rock or the ground stands between ViewLoc and Candidate (other fighters don't count). */
	static bool IsViewBlocked(const UWorld& World, const FVector& ViewLoc, const AActor& Owner, const AActor& Candidate);

	TWeakObjectPtr<AActor> LockedTarget;
};
