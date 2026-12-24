// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeon.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "DAEncounters.h"
#include "Dungeon/DADungeonGarrison.h"
#include "Dungeon/DADungeonKinds.h"
#include "Dungeon/DADungeonKit.h"
#include "Dungeon/DADungeonSettings.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace DADungeonPrivate
{
	constexpr int32 PieceCount = static_cast<int32>(EDADungeonPiece::Count);
	/** The engine cube is this wide, with its pivot in the middle. */
	constexpr double CubeSize = 100.0;

	/** Small things nobody should trip over or get stuck on. */
	bool IsSolid(EDADungeonPiece Piece)
	{
		switch (Piece)
		{
		case EDADungeonPiece::WallTorch:
		case EDADungeonPiece::SkeletonLying:
		case EDADungeonPiece::SkeletonSprawled:
		case EDADungeonPiece::SkeletonSitting:
		case EDADungeonPiece::Rubble:
		case EDADungeonPiece::TentPole:
		case EDADungeonPiece::Sack:
		case EDADungeonPiece::TowerLadder:
		case EDADungeonPiece::HangingRoots:
		case EDADungeonPiece::WallRoots:
		case EDADungeonPiece::FloorRoots:
		case EDADungeonPiece::Stalactite:
			return false;
		default:
			return true;
		}
	}

	void SetSolid(UInstancedStaticMeshComponent& Mesh, bool bSolid)
	{
		Mesh.SetCollisionProfileName(bSolid ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		Mesh.SetCanEverAffectNavigation(bSolid);
	}

	/** Null if the asset is not on this machine. Checks first, because loading a missing one logs a warning each time. */
	template <typename AssetType>
	AssetType* LoadIfHere(const TSoftObjectPtr<AssetType>& Asset)
	{
		if (Asset.IsNull())
		{
			return nullptr;
		}
		if (AssetType* Loaded = Asset.Get())
		{
			return Loaded;
		}
		return FPackageName::DoesPackageExist(Asset.GetLongPackageName()) ? Asset.LoadSynchronous() : nullptr;
	}
}

ADADungeon::ADADungeon()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(false);
	NetDormancy = DORM_DormantAll;
	SetNetUpdateFrequency(2.f);
	SetMinNetUpdateFrequency(0.5f);
	// Farther than any dungeon is wide, so nobody inside loses the floor.
	SetNetCullDistanceSquared(FMath::Square(60000.f));

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	for (int32 Piece = 0; Piece < DADungeonPrivate::PieceCount; ++Piece)
	{
		UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("Piece%d"), Piece));
		Mesh->SetupAttachment(Root);
		DADungeonPrivate::SetSolid(*Mesh, DADungeonPrivate::IsSolid(static_cast<EDADungeonPiece>(Piece)));
		PieceMeshes.Add(Mesh);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	SolidBoxes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SolidBoxes"));
	SolidBoxes->SetupAttachment(Root);
	SolidBoxes->SetStaticMesh(CubeFinder.Object);
	DADungeonPrivate::SetSolid(*SolidBoxes, true);
	LooseBoxes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("LooseBoxes"));
	LooseBoxes->SetupAttachment(Root);
	LooseBoxes->SetStaticMesh(CubeFinder.Object);
	DADungeonPrivate::SetSolid(*LooseBoxes, false);
	HiddenBoxes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("HiddenBoxes"));
	HiddenBoxes->SetupAttachment(Root);
	HiddenBoxes->SetStaticMesh(CubeFinder.Object);
	HiddenBoxes->SetVisibility(false);
	DADungeonPrivate::SetSolid(*HiddenBoxes, true);

	Garrison = CreateDefaultSubobject<UDADungeonGarrison>(TEXT("Garrison"));
}

void ADADungeon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADADungeon, Kit);
	DOREPLIFETIME(ADADungeon, Layout);
	DOREPLIFETIME(ADADungeon, Dressing);
	DOREPLIFETIME(ADADungeon, MeshOverrides);
}

void ADADungeon::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// A client waits for the server's layout.
	if (!HasAuthority())
	{
		return;
	}
	if (bAutoLayout)
	{
		Layout = FDADungeonPlanner::Plan(Seed, Rules);
	}
	Rebuild();
}

void ADADungeon::BeginPlay()
{
	Super::BeginPlay();
	// Placed dungeons load with their layout; on clients OnRep_Build only runs when something differs.
	if (!bBuilt && !Layout.Rooms.IsEmpty())
	{
		Rebuild();
	}
	// Only now is there a floor to stand on.
	Garrison->Populate();
}

ADADungeon* ADADungeon::SpawnGenerated(UWorld& World, const FTransform& Transform, int32 InSeed, const FDADungeonRules& InRules)
{
	if (World.GetNetMode() == NM_Client)
	{
		return nullptr;
	}
	ADADungeon* Dungeon = World.SpawnActorDeferred<ADADungeon>(StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Dungeon)
	{
		Dungeon->Seed = InSeed;
		Dungeon->Rules = InRules;
		Dungeon->FinishSpawning(Transform);
	}
	return Dungeon;
}

ADADungeon* ADADungeon::SpawnFromClass(UWorld& World, TSubclassOf<ADADungeon> DungeonClass, const FTransform& Transform, int32 InSeed, bool bBossAway)
{
	if (World.GetNetMode() == NM_Client)
	{
		return nullptr;
	}
	UClass* Class = DungeonClass ? DungeonClass.Get() : StaticClass();
	ADADungeon* Dungeon = World.SpawnActorDeferred<ADADungeon>(Class, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Dungeon)
	{
		if (Dungeon->bAutoLayout)
		{
			Dungeon->Seed = InSeed;
		}
		Dungeon->Garrison->SetBossAway(bBossAway);
		Dungeon->FinishSpawning(Transform);
	}
	return Dungeon;
}

bool ADADungeon::IsInside(const FVector& WorldLocation) const
{
	const FBox Bounds = FDADungeonKit::BoundsOf(Layout);
	return Bounds.IsValid && Bounds.ExpandBy(100.0).IsInsideOrOn(GetActorTransform().InverseTransformPosition(WorldLocation));
}

EDADungeonLayoutResult ADADungeon::SetLayout(const FDADungeonLayout& NewLayout)
{
	const EDADungeonLayoutResult Result = FDADungeonKit::Validate(NewLayout);
	if (!HasAuthority() || Result != EDADungeonLayoutResult::Ok)
	{
		return Result;
	}
	bAutoLayout = false;
	if (Layout == NewLayout)
	{
		return Result;
	}
	FlushNetDormancy();
	Layout = NewLayout;
	Rebuild();
	if (HasActorBegunPlay())
	{
		Garrison->Populate();
	}
	return Result;
}

TArray<FVector> ADADungeon::GetMarkerLocations(EDADungeonMarkerKind Kind) const
{
	TArray<FVector> Locations;
	for (const FDADungeonMarker& Marker : Layout.Markers)
	{
		if (Marker.Kind == Kind && Layout.Rooms.IsValidIndex(Marker.Room))
		{
			Locations.Add(GetActorTransform().TransformPosition(FDADungeonKit::RoomMiddle(Layout.Rooms[Marker.Room])));
		}
	}
	return Locations;
}

void ADADungeon::Regenerate(int32 NewSeed)
{
	if (!HasAuthority())
	{
		return;
	}
	FlushNetDormancy();
	bAutoLayout = true;
	Seed = NewSeed;
	Layout = FDADungeonPlanner::Plan(Seed, Rules);
	Rebuild();
	if (HasActorBegunPlay())
	{
		Garrison->Populate();
	}
}

int32 ADADungeon::GetRoomAt(const FVector& WorldLocation) const
{
	return IsInside(WorldLocation) ? Map.FindRoom(GetActorTransform().InverseTransformPosition(WorldLocation)) : INDEX_NONE;
}

bool ADADungeon::FindWay(const FVector& From, const FVector& To, FDADungeonStep& OutStep) const
{
	const FTransform& Transform = GetActorTransform();
	if (!IsInside(From) || !IsInside(To) || !Map.FindWay(Transform.InverseTransformPosition(From), Transform.InverseTransformPosition(To), OutStep))
	{
		return false;
	}
	OutStep.Next = Transform.TransformPosition(OutStep.Next);
	return true;
}

void ADADungeon::TryAnotherSeed()
{
#if WITH_EDITOR
	if (bAutoLayout)
	{
		Modify();
		Seed = FMath::RandRange(1, 999999);
		RerunConstructionScripts();
	}
#endif
}

void ADADungeon::OnRep_Build()
{
	bRebuildAfterNotifies = true;
}

void ADADungeon::PostRepNotifies()
{
	Super::PostRepNotifies();
	// Once, however many of the properties arrived together.
	if (bRebuildAfterNotifies)
	{
		bRebuildAfterNotifies = false;
		Rebuild();
	}
}

const FDADungeonMesh* ADADungeon::FindPiece(EDADungeonPiece Piece) const
{
	const FDADungeonMesh* Override = MeshOverrides.FindByPredicate([Piece](const FDADungeonMesh& Entry) { return Entry.Piece == Piece; });
	return Override ? Override : GetDefault<UDADungeonSettings>()->FindMesh(Piece, Kit);
}

void ADADungeon::Clear()
{
	for (UInstancedStaticMeshComponent* Mesh : PieceMeshes)
	{
		if (Mesh)
		{
			Mesh->ClearInstances();
		}
	}
	SolidBoxes->ClearInstances();
	LooseBoxes->ClearInstances();
	HiddenBoxes->ClearInstances();
	for (UPointLightComponent* Light : TorchLights)
	{
		if (IsValid(Light))
		{
			Light->DestroyComponent();
		}
	}
	TorchLights.Reset();
}

void ADADungeon::Rebuild()
{
	using namespace DADungeonPrivate;
	Clear();
	Map.Reset();
	bBuilt = true;

	const EDADungeonLayoutResult Result = FDADungeonKit::Validate(Layout);
	if (Result != EDADungeonLayoutResult::Ok)
	{
		UE_LOG(LogDAEncounters, Warning, TEXT("%s is not built: %s."), *GetName(), *UEnum::GetValueAsString(Result));
		return;
	}

	const TArray<FDADungeonPlacement> Placements = FDADungeonKit::Assemble(Layout, Dressing, Kit);
	if (HasAuthority())
	{
		Map.Build(Layout, Placements);
	}
	TArray<TArray<FTransform>> ByPiece;
	ByPiece.SetNum(PieceCount);
	for (const FDADungeonPlacement& Placement : Placements)
	{
		ByPiece[static_cast<int32>(Placement.Piece)].Add(Placement.Transform);
	}

	const bool bDraws = GetNetMode() != NM_DedicatedServer;
	int32 Missing = 0;
	for (int32 Index = 0; Index < PieceCount && PieceMeshes.IsValidIndex(Index); ++Index)
	{
		const EDADungeonPiece Piece = static_cast<EDADungeonPiece>(Index);
		const bool bSolid = IsSolid(Piece);
		const TArray<FTransform>& Transforms = ByPiece[Index];
		if (Transforms.IsEmpty() || !PieceMeshes[Index] || (!bDraws && !bSolid))
		{
			continue;
		}
		const FDADungeonMesh* Entry = FindPiece(Piece);
		const bool bBoxCollision = Entry && Entry->bBoxCollision;
		// A dedicated server has no use for a mesh nobody bumps into.
		const bool bNeedsMesh = bDraws || !bBoxCollision;
		UStaticMesh* Mesh = Entry && bNeedsMesh ? LoadIfHere(Entry->Mesh) : nullptr;
		if (Mesh)
		{
			UInstancedStaticMeshComponent& Component = *PieceMeshes[Index];
			SetSolid(Component, bSolid && !bBoxCollision);
			Component.SetStaticMesh(Mesh);
			Component.EmptyOverrideMaterials();
			if (UMaterialInterface* Material = bDraws ? LoadIfHere(Entry->Material) : nullptr)
			{
				for (int32 Slot = 0; Slot < Component.GetNumMaterials(); ++Slot)
				{
					Component.SetMaterial(Slot, Material);
				}
			}
			TArray<FTransform> MeshTransforms;
			MeshTransforms.Reserve(Transforms.Num());
			for (const FTransform& Transform : Transforms)
			{
				MeshTransforms.Add(Entry->Fit * Transform);
			}
			Component.AddInstances(MeshTransforms, /*bShouldReturnIndices*/ false);
			if (!bSolid || !bBoxCollision)
			{
				continue;
			}
		}
		Missing += !Mesh && bNeedsMesh ? 1 : 0;
		TArray<FBox> Boxes;
		FDADungeonKit::GetPlaceholder(Piece, Boxes);
		TArray<FTransform> BoxTransforms;
		for (const FTransform& Transform : Transforms)
		{
			for (const FBox& Box : Boxes)
			{
				BoxTransforms.Add(FTransform(FQuat::Identity, Box.GetCenter(), Box.GetSize() / CubeSize) * Transform);
			}
		}
		(Mesh ? HiddenBoxes : bSolid ? SolidBoxes : LooseBoxes)->AddInstances(BoxTransforms, /*bShouldReturnIndices*/ false);
	}
	if (Missing > 0)
	{
		UE_LOG(LogDAEncounters, Warning, TEXT("%s: %d kinds of piece have no mesh here and are grey boxes. See Docs/TDD/16-Barrow-Dungeons.md."), *GetName(), Missing);
	}

	if (bDraws && Dressing.TorchBrightness > 0.f)
	{
		for (const FDADungeonPlacement& Placement : Placements)
		{
			FVector Flame;
			if (FDADungeonKit::GetFlame(Placement.Piece, Flame))
			{
				AddTorchLight(Placement.Transform.TransformPosition(Flame));
			}
		}
	}
}

void ADADungeon::AddTorchLight(const FVector& Location)
{
	const UDADungeonSettings* Settings = GetDefault<UDADungeonSettings>();
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
	// Cleaned up by the editor when it runs the construction again.
	Light->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Light->SetupAttachment(GetRootComponent());
	Light->SetRelativeLocation(Location);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(Settings->TorchBrightness * Dressing.TorchBrightness);
	Light->SetLightColor(Settings->TorchColor);
	Light->SetAttenuationRadius(Settings->TorchReach);
	Light->SetCastShadows(false);
	Light->MaxDrawDistance = Settings->TorchDrawDistance;
	Light->MaxDistanceFadeRange = Settings->TorchDrawDistance * 0.2f;
	Light->RegisterComponent();
	TorchLights.Add(Light);
}

#if !UE_BUILD_SHIPPING
namespace DADungeonConsole
{
	const FName DebugTag(TEXT("DADebugDungeon"));

	/** A generated dungeon high above the first player, who is put in its entrance room. */
	void Show(const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (!Pawn || World->GetNetMode() == NM_Client)
		{
			return;
		}
		FVector Place = Pawn->GetActorLocation() + FVector(0.0, 0.0, 50000.0);
		for (TActorIterator<ADADungeon> It(World); It; ++It)
		{
			if (It->ActorHasTag(DebugTag))
			{
				Place = It->GetActorLocation();
				It->Destroy();
			}
		}
		TArray<FString> Numbers;
		const TSubclassOf<ADADungeon> Kind = DADungeonKinds::TakeKind(Args, Numbers);
		const int32 ShowSeed = Numbers.Num() > 0 ? FCString::Atoi(*Numbers[0]) : FMath::Rand();
		ADADungeon* Dungeon = ADADungeon::SpawnFromClass(*World, Kind, FTransform(Place), ShowSeed);
		if (!Dungeon)
		{
			return;
		}
		Dungeon->Tags.Add(DebugTag);
		const TArray<FVector> Entrances = Dungeon->GetMarkerLocations(EDADungeonMarkerKind::Entrance);
		if (Entrances.Num() > 0)
		{
			Pawn->TeleportTo(Entrances[0] + FVector(0.0, 0.0, 120.0), FRotator::ZeroRotator);
		}
		UE_LOG(LogDAEncounters, Display, TEXT("%s %d: %d rooms and ways."), *Kind->GetName(), ShowSeed, Dungeon->GetLayout().Rooms.Num());
	}

	FAutoConsoleCommandWithWorldAndArgs ShowCommand(TEXT("DA.Dungeon.Show"),
		TEXT("Server: builds a dungeon above the first player and puts them in it. Optional: barrow, hideout or warren, and a seed. Run again for another."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Show));
}
#endif
