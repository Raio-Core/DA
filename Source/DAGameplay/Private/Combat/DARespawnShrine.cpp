// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DARespawnShrine.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

ADARespawnShrine::ADARespawnShrine()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	// Looks only, standing on the root: an engine shape until a pack mesh is drawn over it (DarkAge Placeholder Art).
	// Nobody bumps into it, so it can never trap someone who wakes beside it.
	UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (PlaceholderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(PlaceholderMesh.Object);
	}
	ShrineName = NSLOCTEXT("DarkAge", "DefaultShrineName", "Ashen Shrine");
}

FTransform ADARespawnShrine::GetRespawnTransform() const
{
	const FTransform BaseTransform = GetActorTransform();
	return FTransform(BaseTransform.GetRotation(), BaseTransform.TransformPosition(RespawnOffset), FVector::OneVector);
}

ADARespawnShrine* ADARespawnShrine::FindNearestShrine(const UWorld* World, const FVector& WorldLocation)
{
	if (!World)
	{
		return nullptr;
	}

	ADARespawnShrine* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<ADARespawnShrine> It(World); It; ++It)
	{
		ADARespawnShrine* Candidate = *It;
		if (!Candidate || !Candidate->IsShrineActive())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(WorldLocation, Candidate->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	}
	return Best;
}
