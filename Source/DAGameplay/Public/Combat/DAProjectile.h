// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DACombatHit.h"
#include "GameFramework/Actor.h"
#include "DAProjectile.generated.h"

class UAbilitySystemComponent;
class UProjectileMovementComponent;
class USphereComponent;

/**
 * Server-authoritative ballistic projectile for bows and ranged weapons (Stage 1 Combat).
 * Computes launch direction from MuzzleLocation to the camera's converged AimPoint to eliminate aim parallax,
 * and lands through FDACombatHits::ServerApply, like every other hit.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADAProjectile : public AActor
{
	GENERATED_BODY()

public:
	ADAProjectile();

	/** Computes launch velocity from MuzzleLocation toward AimPoint at Speed (cm/s). */
	static FVector ComputeLaunchVelocity(const FVector& MuzzleLocation, const FVector& AimPoint, float Speed);

	/** Server: InShot lands on whatever is struck first (its origin and hit result are filled in then). A landed shot trains InSkillActivity. */
	void InitializeShot(UAbilitySystemComponent* InSourceASC, const FDACombatHit& InShot, FName InSkillActivity, const FVector& AimPoint, float Speed);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> Movement;

protected:
	UFUNCTION()
	void OnProjectileOverlapOrHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

private:
	TWeakObjectPtr<UAbilitySystemComponent> SourceASC;
	FDACombatHit Shot;
	/** Keeps Shot's tuning asset alive while the arrow flies. */
	UPROPERTY(Transient)
	TObjectPtr<const UDACombatTuningDataAsset> ShotTuning;
	FName SkillActivity;
	bool bImpactHandled = false;
};
