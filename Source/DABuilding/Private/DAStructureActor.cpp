// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAStructureActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "DAPartShape.h"
#include "DAStructureSettings.h"
#include "Engine/AssetManager.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace DAStructureActorPrivate
{
	/** The engine cube is this wide, with its pivot in the middle. */
	constexpr double CubeSize = 100.0;

	/** Looks at the disk once per package. Game thread only. */
	bool IsOnThisMachine(const FSoftObjectPath& Path)
	{
		static TMap<FName, bool> Known;
		const FName Package = Path.GetLongPackageFName();
		if (const bool* Found = Known.Find(Package))
		{
			return *Found;
		}
		return Known.Add(Package, FPackageName::DoesPackageExist(Package.ToString()));
	}

	void Fill(UInstancedStaticMeshComponent& Mesh, const TArray<FTransform>& Copies)
	{
		if (Mesh.GetInstanceCount() > 0)
		{
			Mesh.ClearInstances();
		}
		if (Copies.Num() > 0)
		{
			Mesh.AddInstances(Copies, /*bShouldReturnIndices*/ false);
		}
	}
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
	const auto MakeBoxes = [this, Root](const FString& Name)
	{
		UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*Name);
		Mesh->SetupAttachment(Root);
		Mesh->SetStaticMesh(CubeFinder.Object);
		Mesh->SetMaterial(0, PaintFinder.Object);
		Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Mesh->SetCanEverAffectNavigation(true);
		return Mesh;
	};
	for (int32 Look = 0; Look < static_cast<int32>(EDAShapeLook::Count); ++Look)
	{
		Meshes.Add(MakeBoxes(FString::Printf(TEXT("Look%d"), Look)));
	}
	Solid = MakeBoxes(TEXT("Solid"));
	Solid->SetVisibility(false);
	Solid->SetCastShadow(false);
}

void ADAStructureActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAStructureActor, Looks);
	DOREPLIFETIME(ADAStructureActor, PartChunks);
}

void ADAStructureActor::SetStructure(const FDAStructureLooks& NewLooks, const TArray<FDAStructurePart>* NewParts)
{
	if (!HasAuthority() || (!NewParts && Looks == NewLooks))
	{
		return;
	}
	FlushNetDormancy();
	Looks = NewLooks;
	if (NewParts)
	{
		Parts = *NewParts;
		FDAPartList::Pack(Parts, PartChunks);
	}
	Rebuild();
}

void ADAStructureActor::OnRep_Looks()
{
	Rebuild();
}

void ADAStructureActor::OnRep_PartChunks()
{
	FDAPartList::Unpack(PartChunks, Parts);
	Rebuild();
}

void ADAStructureActor::Rebuild()
{
	using namespace DAStructureActorPrivate;
	if (Looks.NumParts != Parts.Num())
	{
		// The looks and the pieces arrive one after the other. The second one builds it.
		return;
	}
	const double Start = FPlatformTime::Seconds();
	const UDAStructureSettings* Settings = GetDefault<UDAStructureSettings>();
	DrawStats = FDAStructureDrawStats();
	bWaitingForKit = false;

	TArray<FTransform> Plain[static_cast<int32>(EDAShapeLook::Count)];
	TArray<FTransform> Unseen;
	TMap<UStaticMesh*, TArray<FTransform>> Kit;
	const auto AddBox = [](const FDAShapeBox& Box, const FTransform& Place, TArray<FTransform>& Into)
	{
		Into.Add(FTransform(Box.Rotation, Box.Middle, Box.Size / CubeSize) * Place);
	};

	TArray<FDAShapeBox> Boxes;
	if (Parts.Num() == 0)
	{
		FDAStructureShape::MakeHouse(Looks, Settings->House, Boxes);
	}
	else if (Looks.State == EDAStructureState::Staked || Looks.ProgressStep == 0)
	{
		FDAStructureShape::MakePlotStakes(Looks, Boxes);
	}
	else
	{
		LoadKit();
		const bool bDraws = GetNetMode() != NM_DedicatedServer;
		const FDAKitMesh* Entries[static_cast<int32>(EDAPartKind::Count)][static_cast<int32>(EDAPartMaterial::Count)] = {};
		for (const FDAKitMesh& Entry : Settings->Kit)
		{
			if (bDraws && Entry.Kind < EDAPartKind::Count && Entry.Material < EDAPartMaterial::Count)
			{
				const FDAKitMesh*& First = Entries[static_cast<int32>(Entry.Kind)][static_cast<int32>(Entry.Material)];
				First = First ? First : &Entry;
			}
		}

		TArray<FDAShapeBox> PartBoxes;
		for (int32 Index = 0; Index < Parts.Num(); ++Index)
		{
			const FDAStructurePart& Part = Parts[Index];
			if (!FDAPartShape::IsShown(Part, Index, Looks))
			{
				continue;
			}
			const FTransform Place = FDAPartShape::GetPlace(Part, Settings->Parts);
			const FDAKitMesh* Entry = Entries[static_cast<int32>(Part.Kind)][static_cast<int32>(Part.Material)];
			UStaticMesh* Mesh = Entry ? Entry->Mesh.Get() : nullptr;
			++DrawStats.Shown;
			if (Mesh)
			{
				TArray<FTransform>& Copies = Kit.FindOrAdd(Mesh);
				const int32 FirstCopy = Copies.Num();
				FDAPartShape::AddMeshes(Part, Settings->Parts, Entry->Fit, Mesh->GetBoundingBox(), Copies);
				for (int32 Copy = FirstCopy; Copy < Copies.Num(); ++Copy)
				{
					Copies[Copy] = Copies[Copy] * Place;
				}
			}
			else
			{
				++DrawStats.WithoutMesh;
				bWaitingForKit |= Entry != nullptr;
			}

			PartBoxes.Reset();
			FDAPartShape::AddBoxes(Part, Settings->Parts, PartBoxes);
			for (const FDAShapeBox& Box : PartBoxes)
			{
				AddBox(Box, Place, Mesh ? Unseen : Plain[static_cast<int32>(Box.Look)]);
			}
		}
	}
	for (const FDAShapeBox& Box : Boxes)
	{
		AddBox(Box, FTransform::Identity, Plain[static_cast<int32>(Box.Look)]);
	}

	// People walk through a plot that is only marked out.
	const ECollisionEnabled::Type Collision = Looks.State == EDAStructureState::Staked ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics;
	for (int32 Look = 0; Look < Meshes.Num(); ++Look)
	{
		Meshes[Look]->SetCollisionEnabled(Collision);
		Fill(*Meshes[Look], Plain[Look]);
		DrawStats.Boxes += Plain[Look].Num();
	}
	Fill(*Solid, Unseen);
	DrawStats.Boxes += Unseen.Num();
	for (const TPair<UStaticMesh*, TArray<FTransform>>& Pair : Kit)
	{
		FindOrAddKitMesh(Pair.Key);
	}
	for (const TPair<TObjectPtr<UStaticMesh>, TObjectPtr<UInstancedStaticMeshComponent>>& Pair : KitMeshes)
	{
		// Empty for a mesh that is no longer used, which clears it.
		const TArray<FTransform>& Copies = Kit.FindOrAdd(Pair.Key.Get());
		Fill(*Pair.Value, Copies);
		DrawStats.MeshCopies += Copies.Num();
	}
	if (!bPainted && GetNetMode() != NM_DedicatedServer)
	{
		PaintMeshes();
	}
	DrawStats.Milliseconds = (FPlatformTime::Seconds() - Start) * 1000.0;
}

void ADAStructureActor::LoadKit()
{
	if (bKitAsked || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	bKitAsked = true;
	TArray<FSoftObjectPath> Wanted;
	for (const FDAKitMesh& Entry : GetDefault<UDAStructureSettings>()->Kit)
	{
		// The kit is bought and not in the repository, so it may well be missing: asking for it would log an error each time.
		if (!Entry.Mesh.IsNull() && DAStructureActorPrivate::IsOnThisMachine(Entry.Mesh.ToSoftObjectPath()))
		{
			Wanted.AddUnique(Entry.Mesh.ToSoftObjectPath());
		}
	}
	if (Wanted.Num() > 0)
	{
		// The handle is kept so the meshes stay loaded between rebuilds.
		KitLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Wanted), FStreamableDelegate::CreateUObject(this, &ADAStructureActor::OnKitLoaded));
	}
}

void ADAStructureActor::OnKitLoaded()
{
	if (bWaitingForKit)
	{
		Rebuild();
	}
}

UInstancedStaticMeshComponent* ADAStructureActor::FindOrAddKitMesh(UStaticMesh* Mesh)
{
	if (const TObjectPtr<UInstancedStaticMeshComponent>* Known = KitMeshes.Find(Mesh))
	{
		return *Known;
	}
	UInstancedStaticMeshComponent* Added = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
	Added->SetStaticMesh(Mesh);
	Added->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Added->SetCanEverAffectNavigation(false);
	Added->SetupAttachment(GetRootComponent());
	Added->RegisterComponent();
	KitMeshes.Add(Mesh, Added);
	return Added;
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
