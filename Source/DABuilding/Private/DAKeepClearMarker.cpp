// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAKeepClearMarker.h"
#include "Components/BoxComponent.h"
#include "DAStructureSubsystem.h"

ADAKeepClearMarker::ADAKeepClearMarker()
{
	PrimaryActorTick.bCanEverTick = false;
	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	Area->SetBoxExtent(FVector(500.0, 500.0, 200.0));
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetCanEverAffectNavigation(false);
	SetRootComponent(Area);
}

void ADAKeepClearMarker::BeginPlay()
{
	Super::BeginPlay();
	if (UDAStructureSubsystem* Structures = UDAStructureSubsystem::GetServer(this))
	{
		const FVector Extent = Area->GetScaledBoxExtent();
		// The whole path: two streamed levels may each have a marker of the same name.
		Structures->RegisterKeepClear(FName(*GetPathName()), Area->GetComponentTransform(), FVector2D(Extent.X, Extent.Y));
	}
}
