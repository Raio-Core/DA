// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAStructureActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "DAStructureSettings.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace DAStructureActorPrivate
{
	/** The engine cube is this wide, with its pivot in the middle. */
	constexpr double CubeSize = 100.0;
}

ADAStructureActor::ADAStructureActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	NetDormancy = DORM_DormantAll;
	SetNetUpdateFrequency(2.f);
	SetMinNetUpdateFrequency(0.5f);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PaintFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	for (int32 Look = 0; Look < static_cast<int32>(EDAShapeLook::Count); ++Look)
	{
		UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("Look%d"), Look));
		Mesh->SetupAttachment(Root);
		Mesh->SetStaticMesh(CubeFinder.Object);
		Mesh->SetMaterial(0, PaintFinder.Object);
		Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Mesh->SetCanEverAffectNavigation(true);
		Meshes.Add(Mesh);
	}
}

void ADAStructureActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAStructureActor, Looks);
}

void ADAStructureActor::SetLooks(const FDAStructureLooks& NewLooks)
{
	if (!HasAuthority() || Looks == NewLooks)
	{
		return;
	}
	FlushNetDormancy();
	Looks = NewLooks;
	Rebuild();
}

void ADAStructureActor::OnRep_Looks()
{
	Rebuild();
}

void ADAStructureActor::Rebuild()
{
	TArray<FDAShapeBox> Boxes;
	FDAStructureShape::MakeHouse(Looks, GetDefault<UDAStructureSettings>()->House, Boxes);

	TArray<FTransform> Instances[static_cast<int32>(EDAShapeLook::Count)];
	for (const FDAShapeBox& Box : Boxes)
	{
		Instances[static_cast<int32>(Box.Look)].Emplace(Box.Rotation, Box.Middle, Box.Size / DAStructureActorPrivate::CubeSize);
	}

	// People walk through a plot that is only marked out.
	const ECollisionEnabled::Type Collision = Looks.State == EDAStructureState::Staked ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics;
	for (int32 Look = 0; Look < Meshes.Num(); ++Look)
	{
		Meshes[Look]->ClearInstances();
		Meshes[Look]->SetCollisionEnabled(Collision);
		if (Instances[Look].Num() > 0)
		{
			Meshes[Look]->AddInstances(Instances[Look], /*bShouldReturnIndices*/ false);
		}
	}
	if (!bPainted && GetNetMode() != NM_DedicatedServer)
	{
		PaintMeshes();
	}
}

void ADAStructureActor::PaintMeshes()
{
	bPainted = true;
	for (const FDAShapePaint& Paint : GetDefault<UDAStructureSettings>()->Paints)
	{
		const int32 Look = static_cast<int32>(Paint.Look);
		if (!Meshes.IsValidIndex(Look))
		{
			continue;
		}
		if (UMaterialInterface* Material = Paint.Material.LoadSynchronous())
		{
			Meshes[Look]->SetMaterial(0, Material);
		}
		else if (UMaterialInstanceDynamic* Flat = Meshes[Look]->CreateDynamicMaterialInstance(0))
		{
			Flat->SetVectorParameterValue(TEXT("Color"), Paint.Color);
		}
	}
}
