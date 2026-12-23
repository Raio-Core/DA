// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Wildlife/DAStandingAnimal.h"
#include "Animation/DALocomotionAnimInstance.h"
#include "Animation/DASmoothBodies.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Wildlife/DACreatureLooks.h"
#include "Wildlife/DAWildlifeSettings.h"

ADAStandingAnimal::ADAStandingAnimal()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetCanBeDamaged(false);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Blocker = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(RootComponent);
	Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blocker->SetCollisionObjectType(ECC_WorldDynamic);
	Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Blocker->SetGenerateOverlapEvents(false);
	Blocker->CanCharacterStepUpOn = ECB_No;

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADAStandingAnimal::BeginPlay()
{
	Super::BeginPlay();

	const UDAWildlifeSettings* Settings = GetDefault<UDAWildlifeSettings>();
	if (!Settings->bCreatureLooksEnabled)
	{
		return;
	}
	// From where it stands, so every machine picks the same look without a word on the network.
	const FVector Location = GetActorLocation();
	const uint32 Seed = HashCombineFast(GetTypeHash(FMath::RoundToInt32(Location.X)), GetTypeHash(FMath::RoundToInt32(Location.Y)));
	const FDACreatureLook* Look = FDACreatureLooks::Pick(FDACreatureLooks::Get(), CreatureId, Seed);
	// Every machine tries the mesh, the server too: without the pack nobody should bump into something unseen.
	if (!Look || !Look->Dress(*Body))
	{
		return;
	}
	if (Look->CapsuleRadius > 0.f && Look->CapsuleHalfHeight > 0.f)
	{
		const float HalfHeight = FMath::Max(Look->CapsuleRadius, Look->CapsuleHalfHeight);
		Blocker->SetCapsuleSize(Look->CapsuleRadius, HalfHeight);
		Blocker->SetRelativeLocation(FVector(0.f, 0.f, HalfHeight));
		Blocker->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FDACreaturePerformance& Perf = Settings->Performance;
	FDASmoothBodies::ApplyMeshPerformance(*Body, Perf.bUpdateRateOptimizations, Perf.bOnlyAnimateWhenSeen, Perf.DrawDistance,
		Perf.MinLOD, Perf.bCastShadows, Perf.bFixedBounds);

	FDALocomotionSet Set = Look->LoadLocomotion();
	if (Set.Idles.IsEmpty())
	{
		return;
	}
	Set.Walk = nullptr;
	Set.Run = nullptr;
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UDALocomotionAnimInstance::StaticClass());
	if (UDALocomotionAnimInstance* Anim = Cast<UDALocomotionAnimInstance>(Body->GetAnimInstance()))
	{
		Anim->SetLocomotion(Set, Seed);
	}
}
