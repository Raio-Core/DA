// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DAProjectile.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Combat/DACombatFeedback.h"
#include "Combat/DACombatCues.h"
#include "Combat/DACombatTuning.h"
#include "Combat/DASiegeTarget.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"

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

void ADAProjectile::InitializeShot(UAbilitySystemComponent* InSourceASC, const FDACombatHit& InShot, FName InSkillActivity,
	const FVector& AimPoint, float Speed)
{
	SourceASC = InSourceASC;
	Shot = InShot;
	ShotTuning = InShot.Tuning;
	SkillActivity = InSkillActivity;
	// A guard faces the archer, not the point of impact.
	Shot.Origin = GetActorLocation();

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
	UAbilitySystemComponent* TargetASC = OtherActor && OtherActor != GetInstigator()
		? UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(OtherActor) : nullptr;
	if (AttackerASC && TargetASC)
	{
		Shot.HitResult = Hit;
		Shot.SourceObject = this;
		if (FDACombatHits::Landed(FDACombatHits::ServerApply(*AttackerASC, *TargetASC, Shot)))
		{
			FDACombatHits::ServerTrainWeaponSkill(AttackerASC->GetOwnerActor(), OtherActor, SkillActivity);
		}
	}
	else if (IDASiegeTarget* Wall = AttackerASC ? Cast<IDASiegeTarget>(OtherActor) : nullptr)
	{
		Wall->ServerTakeSiegeHit(AttackerASC->GetAvatarActor(), Shot);
	}
	else if (!TargetASC)
	{
		FDACombatFeedback::ServerSendGround(GetInstigator(), Hit.ImpactPoint, Hit.ImpactNormal, Shot.WeaponKind, Shot.bHeavy, /*bMelee*/ false);
		UDACombatCueComponent::ServerReportWorldHit(GetInstigator(), Hit, Shot.bHeavy);
	}

	Destroy();
}
