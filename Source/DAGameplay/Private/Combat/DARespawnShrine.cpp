// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DARespawnShrine.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

ADARespawnShrine::ADARespawnShrine()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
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
