// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DACombatTuning.h"
#include "GameFramework/Actor.h"
#include "Items/DAWeaponTypes.h"
#include "DAProjectile.generated.h"

class UAbilitySystemComponent;
class UGameplayEffect;
class UProjectileMovementComponent;
class USphereComponent;

/**
 * Server-authoritative ballistic projectile for bows and ranged weapons (Stage 1 Combat).
 * Computes launch direction from MuzzleLocation to the camera's converged AimPoint to eliminate aim parallax,
 * and resolves Block / Parry / Dodge i-frames through FDACombatRules::ResolveDefense on impact.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADAProjectile : public AActor
{
	GENERATED_BODY()

public:
	ADAProjectile();

	/** Computes launch velocity from MuzzleLocation toward AimPoint at Speed (cm/s). */
	static FVector ComputeLaunchVelocity(const FVector& MuzzleLocation, const FVector& AimPoint, float Speed);

	void InitializeShot(
		UAbilitySystemComponent* InSourceASC,
		TSubclassOf<UGameplayEffect> InDamageEffect,
		float InBaseDamage,
		EDADamageType InDamageType,
		const FDACombatTuningSettings& InTuning,
		const FVector& AimPoint,
		float Speed);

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
	TSubclassOf<UGameplayEffect> DamageEffect;
	float BaseDamage = 0.f;
	EDADamageType DamageType = EDADamageType::Pierce;
	FDACombatTuningSettings Tuning;
	bool bImpactHandled = false;
};
