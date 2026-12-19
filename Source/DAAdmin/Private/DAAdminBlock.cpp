// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminBlock.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ADAAdminBlock::ADAAdminBlock()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	bNetLoadOnClient = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Mesh->SetMobility(EComponentMobility::Movable);
	RootComponent = Mesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	// Order matches EDAAdminShape.
	ShapeMeshes = { Cube.Object, Cylinder.Object, Sphere.Object, Cone.Object, Plane.Object };
}

void ADAAdminBlock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAAdminBlock, BlockMesh);
	DOREPLIFETIME(ADAAdminBlock, BlockMaterial);
}

void ADAAdminBlock::ServerSetLook(UStaticMesh* InMesh, UMaterialInterface* InMaterial)
{
	BlockMesh = InMesh;
	BlockMaterial = InMaterial;
	OnRep_Look();
}

UStaticMesh* ADAAdminBlock::GetShapeMesh(uint8 Shape) const
{
	return ShapeMeshes.IsValidIndex(Shape) ? ShapeMeshes[Shape].Get() : nullptr;
}

void ADAAdminBlock::OnRep_Look()
{
	if (Mesh)
	{
		Mesh->SetStaticMesh(BlockMesh);
		if (BlockMaterial)
		{
			Mesh->SetMaterial(0, BlockMaterial);
		}
	}
}
