// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Wildlife/DAStandingAnimal.h"
#include "Animation/DALocomotionAnimInstance.h"
#include "Animation/DASmoothBodies.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Performance/DAPerformanceSettings.h"
#include "TimerManager.h"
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
	// Keeps running while awake, so the settings and da.Perf.Enabled can be changed in play. Spread out, so a whole map of
	// animals does not check on the same frame.
	const float Check = FMath::Max(0.1f, GetDefault<UDAPerformanceSettings>()->TownAnimals.CheckSeconds);
	GetWorldTimerManager().SetTimer(SleepTimer, this, &ADAStandingAnimal::CheckSleep, Check, true, FMath::FRandRange(0.5f, 1.f) * Check);

	if (GetNetMode() == NM_DedicatedServer)
	{
		Body->SetComponentTickEnabled(false); // Nobody sees it here.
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

void ADAStandingAnimal::CheckSleep()
{
	bool bWantsSleep = false;
	const FDATownAnimalPerformance& Rules = GetDefault<UDAPerformanceSettings>()->TownAnimals;
	if (Rules.bSleepWhenFar && FDAPerformanceRules::IsEnabled())
	{
		// A client only knows its own player here, which is all its copy of the animal is for.
		double NearestSq = TNumericLimits<double>::Max();
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr)
			{
				NearestSq = FMath::Min(NearestSq, FVector::DistSquared(Pawn->GetActorLocation(), GetActorLocation()));
			}
		}
		bWantsSleep = FDAPerformanceRules::FarEnoughToSleep(Rules, bAsleep, NearestSq);
	}
	if (bWantsSleep != bAsleep)
	{
		SetAsleep(bWantsSleep);
	}
}

void ADAStandingAnimal::SetAsleep(bool bSleep)
{
	bAsleep = bSleep;
	if (GetNetMode() != NM_DedicatedServer)
	{
		// The clip and its time stay in the anim instance, so it wakes in the pose it fell asleep in.
		Body->SetComponentTickEnabled(!bAsleep);
	}
	// Pawns are all the blocker stops. Set on the body, not the component: the component would tell the navigation system,
	// which rebuilds the ground around the animal (RuntimeGeneration=Dynamic) every time someone walks into or out of town.
	const bool bSolid = !bAsleep || !GetDefault<UDAPerformanceSettings>()->TownAnimals.bSleepCollision;
	Blocker->BodyInstance.SetResponseToChannel(ECC_Pawn, bSolid ? ECR_Block : ECR_Ignore);
}
