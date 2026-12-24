// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAStructureActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "DAKeepSubsystem.h"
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

	constexpr int32 NumLooks = static_cast<int32>(EDAShapeLook::Count);
	/** Number of the unseen boxes, see GetDrawn. Kit meshes follow. */
	constexpr int32 SolidMesh = NumLooks;

	FTransform PlaceCube(const FDAShapeBox& Box, const FTransform& Place)
	{
		return FTransform(Box.Rotation, Box.Middle, Box.Size / CubeSize) * Place;
	}
}

bool ADAStructureActor::ServerTakeSiegeHit(AActor* Attacker, const FDACombatHit& Hit)
{
	UDAKeepSubsystem* Keeps = HasAuthority() ? UDAKeepSubsystem::GetServer(this) : nullptr;
	return Keeps && Keeps->TakeHit(FDAStructureId(Looks.Id), Attacker, Hit);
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
		// Only the entries that differ from the last list are sent.
		FDAPartList::Pack(Parts, PartChunks);
	}
	ForceNetUpdate();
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
	if (Parts.Num() == 0 || Looks.State == EDAStructureState::Staked || Looks.ProgressStep == 0)
	{
		DrawBoxes();
	}
	else
	{
		UpdatePieces();
	}

	// People walk through a plot that is only marked out.
	const ECollisionEnabled::Type Collision = Looks.State == EDAStructureState::Staked ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics;
	DrawStats = FDAStructureDrawStats();
	for (int32 Mesh = 0; Mesh < SolidMesh + 1 + KitMeshes.Num(); ++Mesh)
	{
		UInstancedStaticMeshComponent* Component = GetDrawn(Mesh);
		(Mesh <= SolidMesh ? DrawStats.Boxes : DrawStats.MeshCopies) += Component->GetInstanceCount();
		if (Mesh < SolidMesh && Component->GetCollisionEnabled() != Collision)
		{
			Component->SetCollisionEnabled(Collision);
		}
	}
	DrawStats.Shown = Copies.NumPieces();
	DrawStats.WithoutMesh = WithoutMesh.Num();
	if (!bPainted && GetNetMode() != NM_DedicatedServer)
	{
		PaintMeshes();
	}
	DrawStats.Milliseconds = (FPlatformTime::Seconds() - Start) * 1000.0;
}

UInstancedStaticMeshComponent* ADAStructureActor::GetDrawn(int32 Mesh) const
{
	using namespace DAStructureActorPrivate;
	return Mesh < SolidMesh ? Meshes[Mesh] : (Mesh == SolidMesh ? Solid : KitMeshes[Mesh - SolidMesh - 1]);
}

void ADAStructureActor::ClearDrawn()
{
	for (int32 Mesh = 0; Mesh < DAStructureActorPrivate::SolidMesh + 1 + KitMeshes.Num(); ++Mesh)
	{
		if (UInstancedStaticMeshComponent* Component = GetDrawn(Mesh); Component->GetInstanceCount() > 0)
		{
			Component->ClearInstances();
		}
	}
	Copies.Reset();
	WithoutMesh.Reset();
}

void ADAStructureActor::DrawBoxes()
{
	using namespace DAStructureActorPrivate;
	const UDAStructureSettings* Settings = GetDefault<UDAStructureSettings>();
	ClearDrawn();
	TArray<FDAShapeBox> Boxes;
	// A player's plot is staked out whole, because nobody knows yet what will stand on it.
	const bool bWholePlot = Parts.Num() > 0 || (Looks.State == EDAStructureState::Staked && Settings->Players.FindPlot(Looks.Purpose));
	if (bWholePlot)
	{
		FDAStructureShape::MakePlotStakes(Looks, Boxes);
	}
	else
	{
		FDAStructureShape::MakeHouse(Looks, Settings->House, Boxes);
	}
	TArray<FTransform> Cubes[NumLooks];
	for (const FDAShapeBox& Box : Boxes)
	{
		Cubes[static_cast<int32>(Box.Look)].Add(PlaceCube(Box, FTransform::Identity));
	}
	for (int32 Look = 0; Look < NumLooks; ++Look)
	{
		if (Cubes[Look].Num() > 0)
		{
			Meshes[Look]->AddInstances(Cubes[Look], /*bShouldReturnIndices*/ false);
		}
	}
}

void ADAStructureActor::TakeOutPiece(uint32 Piece)
{
	Copies.Remove(Piece, [this](int32 Mesh, int32 Index, int32 Last)
	{
		UInstancedStaticMeshComponent* Component = GetDrawn(Mesh);
		if (Index != Last)
		{
			FTransform Mover;
			Component->GetInstanceTransform(Last, Mover, /*bWorldSpace*/ false);
			Component->UpdateInstanceTransform(Index, Mover, /*bWorldSpace*/ false, /*bMarkRenderStateDirty*/ true, /*bTeleport*/ true);
		}
		Component->RemoveInstance(Last);
	});
	WithoutMesh.Remove(Piece);
}

void ADAStructureActor::UpdatePieces()
{
	using namespace DAStructureActorPrivate;
	const UDAStructureSettings* Settings = GetDefault<UDAStructureSettings>();
	LoadKit();
	if (Copies.NumPieces() == 0)
	{
		// Stakes or a plain house may be standing here.
		ClearDrawn();
	}

	const FDAKitMesh* Entries[static_cast<int32>(EDAPartKind::Count)][static_cast<int32>(EDAPartMaterial::Count)] = {};
	if (GetNetMode() != NM_DedicatedServer)
	{
		for (const FDAKitMesh& Entry : Settings->Kit)
		{
			if (Entry.Kind < EDAPartKind::Count && Entry.Material < EDAPartMaterial::Count)
			{
				const FDAKitMesh*& First = Entries[static_cast<int32>(Entry.Kind)][static_cast<int32>(Entry.Material)];
				First = First ? First : &Entry;
			}
		}
	}
	const auto FindEntry = [&Entries](const FDAStructurePart& Part) { return Entries[static_cast<int32>(Part.Kind)][static_cast<int32>(Part.Material)]; };

	// What should be there. A piece drawn as boxes whose mesh has arrived since is drawn again.
	TMap<uint32, int32> Wanted;
	Wanted.Reserve(Parts.Num());
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (FDAPartShape::IsShown(Parts[Index], Index, Looks))
		{
			Wanted.Add(FDAPartList::Pack(Parts[Index]), Index);
		}
	}
	TArray<uint32> Drawn;
	Copies.GetPieces(Drawn);
	TArray<uint32> Gone;
	for (const uint32 Piece : Drawn)
	{
		const int32* Index = Wanted.Find(Piece);
		const FDAKitMesh* Entry = Index && WithoutMesh.Contains(Piece) ? FindEntry(Parts[*Index]) : nullptr;
		if (!Index || (Entry && Entry->Mesh.Get()))
		{
			Gone.Add(Piece);
		}
	}
	if (Gone.Num() > Drawn.Num() / 2)
	{
		ClearDrawn();
	}
	else
	{
		for (const uint32 Piece : Gone)
		{
			TakeOutPiece(Piece);
		}
	}

	TMap<int32, TArray<FTransform>> Added;
	TArray<FDAShapeBox> Boxes;
	TArray<FTransform> KitCopies;
	for (const TPair<uint32, int32>& Pair : Wanted)
	{
		const uint32 Piece = Pair.Key;
		if (Copies.Contains(Piece))
		{
			continue;
		}
		const FDAStructurePart& Part = Parts[Pair.Value];
		const FTransform Place = FDAPartShape::GetPlace(Part, Settings->Parts);
		const FDAKitMesh* Entry = FindEntry(Part);
		UStaticMesh* KitMesh = Entry ? Entry->Mesh.Get() : nullptr;
		if (KitMesh)
		{
			const int32 Mesh = FindOrAddKitMesh(KitMesh);
			KitCopies.Reset();
			FDAPartShape::AddMeshes(Part, Settings->Parts, Entry->Fit, KitMesh->GetBoundingBox(), KitCopies);
			TArray<FTransform>& Into = Added.FindOrAdd(Mesh);
			for (const FTransform& Copy : KitCopies)
			{
				Into.Add(Copy * Place);
			}
			Copies.Add(Piece, Mesh, KitCopies.Num());
		}
		else
		{
			WithoutMesh.Add(Piece);
		}
		Boxes.Reset();
		FDAPartShape::AddBoxes(Part, Settings->Parts, Boxes);
		for (const FDAShapeBox& Box : Boxes)
		{
			const int32 Mesh = KitMesh ? SolidMesh : static_cast<int32>(Box.Look);
			Added.FindOrAdd(Mesh).Add(PlaceCube(Box, Place));
			Copies.Add(Piece, Mesh);
		}
	}
	for (const TPair<int32, TArray<FTransform>>& Pair : Added)
	{
		GetDrawn(Pair.Key)->AddInstances(Pair.Value, /*bShouldReturnIndices*/ false);
	}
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
	if (WithoutMesh.Num() > 0)
	{
		Rebuild();
	}
}

int32 ADAStructureActor::FindOrAddKitMesh(UStaticMesh* Mesh)
{
	const int32 First = DAStructureActorPrivate::SolidMesh + 1;
	const int32 Known = KitMeshes.IndexOfByPredicate([Mesh](const TObjectPtr<UInstancedStaticMeshComponent>& Kit) { return Kit->GetStaticMesh() == Mesh; });
	if (Known != INDEX_NONE)
	{
		return First + Known;
	}
	UInstancedStaticMeshComponent* Added = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
	Added->SetStaticMesh(Mesh);
	Added->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Added->SetCanEverAffectNavigation(false);
	Added->SetupAttachment(GetRootComponent());
	Added->RegisterComponent();
	return First + KitMeshes.Add(Added);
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
