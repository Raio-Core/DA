// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DAProjectile.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Components/SphereComponent.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameplayEffect.h"

ADAProjectile::ADAProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);
	InitialLifeSpan = 4.0f;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(8.f);
	Collision->SetCollisionProfileName(TEXT("Projectile"));
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	SetRootComponent(Collision);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->InitialSpeed = 4200.f;
	Movement->MaxSpeed = 6000.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->bShouldBounce = false;
	Movement->ProjectileGravityScale = 0.35f;

	Collision->OnComponentHit.AddDynamic(this, &ADAProjectile::OnProjectileOverlapOrHit);
}

FVector ADAProjectile::ComputeLaunchVelocity(const FVector& MuzzleLocation, const FVector& AimPoint, float Speed)
{
	const FVector Dir = (AimPoint - MuzzleLocation).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	return Dir * FMath::Max(100.f, Speed);
}

void ADAProjectile::InitializeShot(
	UAbilitySystemComponent* InSourceASC,
	TSubclassOf<UGameplayEffect> InDamageEffect,
	float InBaseDamage,
	EDADamageType InDamageType,
	const FDACombatTuningSettings& InTuning,
	const FVector& AimPoint,
	float Speed)
{
	SourceASC = InSourceASC;
	DamageEffect = InDamageEffect;
	BaseDamage = FMath::Max(0.f, InBaseDamage);
	DamageType = InDamageType;
	Tuning = InTuning;

	if (AActor* InstigatorActor = GetInstigator())
	{
		Collision->IgnoreActorWhenMoving(InstigatorActor, true);
	}

	const FVector LaunchVel = ComputeLaunchVelocity(GetActorLocation(), AimPoint, Speed > 0.f ? Speed : Movement->InitialSpeed);
	Movement->Velocity = LaunchVel;
	SetActorRotation(LaunchVel.Rotation());
}

void ADAProjectile::OnProjectileOverlapOrHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	if (!HasAuthority() || bImpactHandled)
	{
		return;
	}
	bImpactHandled = true;

	UAbilitySystemComponent* AttackerASC = SourceASC.Get();
	if (OtherActor && OtherActor != GetInstigator() && AttackerASC && DamageEffect)
	{
		if (UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(OtherActor))
		{
			if (!TargetASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead))
			{
				const UDAAttributeSet* TargetAttrs = TargetASC->GetSet<UDAAttributeSet>();
				const FDADefenseResolution Defense = FDACombatRules::ResolveDefense(
					BaseDamage,
					TargetASC->HasMatchingGameplayTag(DAGameplayTags::State_Invulnerable),
					TargetASC->HasMatchingGameplayTag(DAGameplayTags::State_Parrying),
					TargetASC->HasMatchingGameplayTag(DAGameplayTags::State_Blocking),
					false,
					TargetAttrs ? TargetAttrs->GetPosture() : 0.f,
					TargetAttrs ? TargetAttrs->GetStamina() : 0.f,
					Tuning);

				if (Defense.bParried)
				{
					if (UDAAttributeSet* SourceAttrs = const_cast<UDAAttributeSet*>(AttackerASC->GetSet<UDAAttributeSet>()))
					{
						const float NewPosture = FMath::Max(0.f, SourceAttrs->GetPosture() - Defense.AttackerPostureDamage);
						SourceAttrs->SetPosture(NewPosture);
						if (NewPosture <= 0.f)
						{
							AttackerASC->AddLooseGameplayTag(DAGameplayTags::State_PostureBroken);
							SourceAttrs->OnPostureBroken.Broadcast(TargetASC->GetAvatarActor());
						}
					}
					Destroy();
					return;
				}

				if (Defense.bBlocked)
				{
					if (Defense.DefenderStaminaCost > 0.f)
					{
						if (UDAAbilitySystemComponent* TargetDAASC = Cast<UDAAbilitySystemComponent>(TargetASC))
						{
							TargetDAASC->SpendStamina(Defense.DefenderStaminaCost);
						}
					}
					if (UDAAttributeSet* MutableTargetAttrs = const_cast<UDAAttributeSet*>(TargetAttrs))
					{
						const float NewPosture = FMath::Max(0.f, MutableTargetAttrs->GetPosture() - Defense.DefenderPostureDamage);
						MutableTargetAttrs->SetPosture(NewPosture);
						if (Defense.bPostureBroken)
						{
							const FGameplayTagContainer BlockAbilityTags(DAGameplayTags::Ability_Block);
							TargetASC->CancelAbilities(&BlockAbilityTags);
							TargetASC->AddLooseGameplayTag(DAGameplayTags::State_PostureBroken);
							MutableTargetAttrs->OnPostureBroken.Broadcast(AttackerASC->GetAvatarActor());
						}
					}
				}

				FGameplayEffectContextHandle Context = AttackerASC->MakeEffectContext();
				Context.AddHitResult(Hit);
				Context.AddSourceObject(this);
				FGameplayEffectSpecHandle Spec = AttackerASC->MakeOutgoingSpec(DamageEffect, 1.f, Context);
				if (Spec.IsValid())
				{
					Spec.Data->SetSetByCallerMagnitude(DAGameplayTags::Data_Damage, BaseDamage);
					Spec.Data->AddDynamicAssetTag(FDAWeaponRules::DamageTypeTag(DamageType));
					AttackerASC->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetASC);
				}
			}
		}
	}

	Destroy();
}
