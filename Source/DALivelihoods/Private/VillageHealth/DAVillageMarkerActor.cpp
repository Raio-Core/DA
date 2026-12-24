// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "VillageHealth/DAVillageMarkerActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "VillageHealth/DAVillageHealthSettings.h"

namespace DAVillageMarkerPrivate
{
	void Quiet(UStaticMeshComponent* Mesh)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetMobility(EComponentMobility::Movable);
	}
}

ADAVillageMarkerActor::ADAVillageMarkerActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	MainMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MainMesh"));
	RootComponent = MainMesh;
	DAVillageMarkerPrivate::Quiet(MainMesh);

	BarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarMesh"));
	BarMesh->SetupAttachment(MainMesh);
	DAVillageMarkerPrivate::Quiet(BarMesh);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	FallbackCube = CubeFinder.Object;
	FallbackCylinder = CylinderFinder.Object;
}

void ADAVillageMarkerActor::InitMarker(EDAVillageMarkerKind InKind)
{
	MarkerKind = InKind;
	const UDAVillageHealthSettings* Settings = GetDefault<UDAVillageHealthSettings>();

	if (InKind == EDAVillageMarkerKind::SaltRing)
	{
		UStaticMesh* RingMesh = Settings->SaltRingMesh.LoadSynchronous();
		MainMesh->SetStaticMesh(RingMesh ? RingMesh : FallbackCylinder.Get());
		// The basic cylinder is 100 cm wide and tall: flatten it into a 4 m ring of salt.
		MainMesh->SetRelativeScale3D(RingMesh ? FVector::OneVector : FVector(4.f, 4.f, 0.02f));
		BarMesh->SetVisibility(false);
		return;
	}

	UStaticMesh* CrossMesh = Settings->CrossMesh.LoadSynchronous();
	if (CrossMesh)
	{
		MainMesh->SetStaticMesh(CrossMesh);
		MainMesh->SetRelativeScale3D(FVector::OneVector);
		BarMesh->SetVisibility(false);
		return;
	}
	// Grey-box cross, about 1.4 m tall, standing on the ground.
	MainMesh->SetStaticMesh(FallbackCube.Get());
	MainMesh->SetRelativeScale3D(FVector(0.1f, 0.1f, 1.4f));
	BarMesh->SetStaticMesh(FallbackCube.Get());
	BarMesh->SetUsingAbsoluteScale(true);
	BarMesh->SetRelativeScale3D(FVector(0.1f, 0.7f, 0.1f));
	BarMesh->SetRelativeLocation(FVector(0.f, 0.f, 20.f));
	BarMesh->SetVisibility(true);
}
