// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAInstancedScatter.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

ADAInstancedScatter::ADAInstancedScatter()
{
	// Ground traces for villagers look past anything with this tag (see DASimulationNpcProxySubsystem).
	Tags.Add(TEXT("DA.Scenery"));

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	SetRootComponent(Root);
}

void ADAInstancedScatter::AddInstances(UStaticMesh* Mesh, const TArray<UMaterialInterface*>& Materials,
	const TArray<FTransform>& Transforms, bool bCollision, float CullEnd)
{
	if (!Mesh || Transforms.IsEmpty())
	{
		return;
	}

	UHierarchicalInstancedStaticMeshComponent* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, NAME_None, RF_Transactional);
	Component->CreationMethod = EComponentCreationMethod::Instance;
	Component->SetMobility(EComponentMobility::Static);
	Component->SetStaticMesh(Mesh);
	for (int32 Index = 0; Index < Materials.Num(); ++Index)
	{
		Component->SetMaterial(Index, Materials[Index]);
	}
	Component->SetCollisionProfileName(bCollision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	Component->SetCanEverAffectNavigation(bCollision);
	if (CullEnd > 0.f)
	{
		Component->SetCullDistances(FMath::TruncToInt(CullEnd * 0.8f), FMath::TruncToInt(CullEnd));
	}
	Component->SetupAttachment(GetRootComponent());
	AddInstanceComponent(Component);
	Component->RegisterComponent();
	Component->AddInstances(Transforms, false, true);
}
