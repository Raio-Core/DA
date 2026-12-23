// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAWorldStreamingLibrary.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "DAInstancedScatter.h"
#include "DAWorldStreamingSettings.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "WorldPartition/HLOD/HLODActor.h"
#include "WorldPartition/HLOD/HLODLayer.h"
#include "WorldPartition/RuntimeHashSet/RuntimePartitionLHGrid.h"
#include "WorldPartition/RuntimeHashSet/WorldPartitionRuntimeHashSet.h"
#include "WorldPartition/WorldPartition.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogDAWorldStreaming, Log, All);

namespace DAWorldStreaming
{
	static const TCHAR* CellMark = TEXT("_cell_");
	static constexpr float CmPerMeter = 100.f;

#if WITH_EDITOR
	static const FName DistantSetupName(TEXT("Distant"));

	static UWorldPartitionRuntimeHashSet* GetHashSet(const UWorld* World)
	{
		const UWorldPartition* Partition = World ? World->GetWorldPartition() : nullptr;
		return Partition ? Cast<UWorldPartitionRuntimeHashSet>(Partition->RuntimeHash) : nullptr;
	}

	/** The partition every actor without a grid of its own uses: the first. */
	static URuntimePartitionLHGrid* GetMainGrid(const UWorldPartitionRuntimeHashSet& HashSet, FName& OutName)
	{
		const TArray<FName> Names = HashSet.GetRuntimePartitionNames();
		OutName = Names.IsEmpty() ? NAME_None : Names[0];
		return Names.IsEmpty() ? nullptr : Cast<URuntimePartitionLHGrid>(HashSet.GetRuntimePartition(OutName));
	}

	static uint32 ToCellSize(float Meters)
	{
		return static_cast<uint32>(FMath::RoundToInt32(Meters * CmPerMeter));
	}

	static bool SetGrid(URuntimePartitionLHGrid& Grid, float CellMeters, float RangeMeters)
	{
		// The engine has a getter for the cell size but no setter.
		const FUInt32Property* CellSize = FindFProperty<FUInt32Property>(URuntimePartitionLHGrid::StaticClass(), TEXT("CellSize"));
		if (!CellSize)
		{
			return false;
		}
		Grid.Modify();
		CellSize->SetPropertyValue_InContainer(&Grid, ToCellSize(CellMeters));
		Grid.LoadingRange = FMath::RoundToInt32(RangeMeters * CmPerMeter);
		return true;
	}

	static bool HasGrid(const URuntimePartitionLHGrid& Grid, float CellMeters, float RangeMeters)
	{
		return Grid.GetCellSize() == ToCellSize(CellMeters) && Grid.LoadingRange == FMath::RoundToInt32(RangeMeters * CmPerMeter);
	}

	static EHLODLayerType ToLayerType(EDADistantSceneryKind Kind)
	{
		switch (Kind)
		{
		case EDADistantSceneryKind::Merged:
			return EHLODLayerType::MeshMerge;
		case EDADistantSceneryKind::Simplified:
			return EHLODLayerType::MeshSimplify;
		case EDADistantSceneryKind::Approximated:
			return EHLODLayerType::MeshApproximate;
		default:
			return EHLODLayerType::Instancing;
		}
	}

	static UHLODLayer* FindOrCreateLayer(const FDADistantSceneryLayer& Rule, const FString& Folder)
	{
		const FString AssetName = FString::Printf(TEXT("HLOD_%s"), *Rule.Name.ToString());
		const FString PackageName = Folder / AssetName;
		if (UHLODLayer* Existing = LoadObject<UHLODLayer>(nullptr, *(PackageName + TEXT(".") + AssetName), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return Existing;
		}

		UPackage* Package = CreatePackage(*PackageName);
		UHLODLayer* Layer = NewObject<UHLODLayer>(Package, *AssetName, RF_Public | RF_Standalone | RF_Transactional);
		Layer->SetLayerType(ToLayerType(Rule.Kind));

		// Announcing the change is what makes the layer create the build settings of its type.
		FPropertyChangedEvent Changed(FindFProperty<FProperty>(UHLODLayer::StaticClass(), UHLODLayer::GetLayerTypePropertyName()));
		static_cast<UObject*>(Layer)->PostEditChangeProperty(Changed);

		FAssetRegistryModule::AssetCreated(Layer);
		Package->MarkPackageDirty();
		return Layer;
	}

	/** The level's layer for a rule, as ApplyGrid stored it. */
	static UHLODLayer* FindLayer(const UWorld* World, const FDADistantSceneryLayer& Rule)
	{
		const UWorldPartitionRuntimeHashSet* HashSet = GetHashSet(World);
		FName MainName;
		if (!HashSet || !GetMainGrid(*HashSet, MainName))
		{
			return nullptr;
		}
		const FName AssetName(*FString::Printf(TEXT("HLOD_%s"), *Rule.Name.ToString()));
		for (const UHLODLayer* Layer : HashSet->GetHLODSetupLayers(MainName, DistantSetupName))
		{
			if (Layer && Layer->GetFName() == AssetName)
			{
				return const_cast<UHLODLayer*>(Layer);
			}
		}
		return nullptr;
	}

	/** What the settings ask of one actor. */
	struct FRule
	{
		bool bStreams = false;
		const FDADistantSceneryLayer* Layer = nullptr;
	};

	static FRule GetRule(const AActor& Actor)
	{
		FRule Rule;
		const FString Label = Actor.GetActorLabel();
		if (Actor.IsA<ADAInstancedScatter>() && FDASceneryCells::IsCellLabel(Label))
		{
			const UDAWorldStreamingSettings* Settings = GetDefault<UDAWorldStreamingSettings>();
			Rule.bStreams = !Settings->IsAlwaysLoaded(Label);
			Rule.Layer = Rule.bStreams ? Settings->FindDistantLayer(Label) : nullptr;
		}
		return Rule;
	}
#endif
}

FIntPoint FDASceneryCells::CellAt(const FVector& Location, double CellSize)
{
	return FIntPoint(FMath::FloorToInt32(Location.X / CellSize), FMath::FloorToInt32(Location.Y / CellSize));
}

FVector FDASceneryCells::CellCenter(const FIntPoint& Cell, double CellSize)
{
	return FVector((Cell.X + 0.5) * CellSize, (Cell.Y + 0.5) * CellSize, 0.0);
}

FString FDASceneryCells::CellLabel(const FString& Label, const FIntPoint& Cell)
{
	return FString::Printf(TEXT("%s%s%d_%d"), *Label, DAWorldStreaming::CellMark, Cell.X, Cell.Y);
}

bool FDASceneryCells::IsCellLabel(const FString& Label)
{
	return Label.Contains(DAWorldStreaming::CellMark, ESearchCase::CaseSensitive);
}

FString FDASceneryCells::BaseLabel(const FString& Label)
{
	const int32 Mark = Label.Find(DAWorldStreaming::CellMark, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	return Mark == INDEX_NONE ? Label : Label.Left(Mark);
}

bool FDASceneryCells::IsInAnyGroup(const FString& Label, const TArray<FName>& Groups)
{
	const FString Base = BaseLabel(Label);
	return Groups.ContainsByPredicate([&Base](const FName& Group)
	{
		return !Group.IsNone() && Base.EndsWith(TEXT("_") + Group.ToString(), ESearchCase::IgnoreCase);
	});
}

bool UDAWorldStreamingLibrary::IsPartitioned(const UWorld* World)
{
	return World && World->IsPartitionedWorld();
}

int32 UDAWorldStreamingLibrary::CountMissingMeshes(const ADAInstancedScatter* Scatter)
{
	int32 Missing = 0;
	if (Scatter)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Components(Scatter);
		for (const UInstancedStaticMeshComponent* Component : Components)
		{
			Missing += Component->GetStaticMesh() ? 0 : 1;
		}
	}
	return Missing;
}

int32 UDAWorldStreamingLibrary::SplitScenery(ADAInstancedScatter* Scatter)
{
#if WITH_EDITOR
	UWorld* World = Scatter ? Scatter->GetWorld() : nullptr;
	const UDAWorldStreamingSettings* Settings = GetDefault<UDAWorldStreamingSettings>();
	const FString Label = Scatter ? Scatter->GetActorLabel() : FString();
	if (!World || FDASceneryCells::IsCellLabel(Label) || Settings->IsAlwaysLoaded(Label))
	{
		return 0;
	}

	const double CellSize = DAWorldStreaming::ToCellSize(FMath::Max(Settings->CellSizeMeters, 1.f));
	TMap<FIntPoint, ADAInstancedScatter*> Chunks;
	int32 Expected = 0;

	TInlineComponentArray<UInstancedStaticMeshComponent*> Components(Scatter);
	for (const UInstancedStaticMeshComponent* Component : Components)
	{
		UStaticMesh* Mesh = Component->GetStaticMesh();
		if (!Mesh)
		{
			continue;
		}

		TMap<FIntPoint, TArray<FTransform>> Instances;
		for (int32 Index = 0; Index < Component->GetInstanceCount(); ++Index)
		{
			FTransform Transform;
			if (Component->GetInstanceTransform(Index, Transform, /*bWorldSpace*/ true))
			{
				Instances.FindOrAdd(FDASceneryCells::CellAt(Transform.GetLocation(), CellSize)).Add(Transform);
			}
		}
		Expected += Component->GetInstanceCount();

		TArray<UMaterialInterface*> Materials;
		for (const TObjectPtr<UMaterialInterface>& Material : Component->OverrideMaterials)
		{
			Materials.Add(Material);
		}
		const bool bCollision = Component->GetCollisionProfileName() == UCollisionProfile::BlockAll_ProfileName;

		for (const TPair<FIntPoint, TArray<FTransform>>& Cell : Instances)
		{
			ADAInstancedScatter*& Chunk = Chunks.FindOrAdd(Cell.Key);
			if (!Chunk)
			{
				// At the chunk's centre, not the world's, so that World Partition puts it in the right cell.
				Chunk = World->SpawnActor<ADAInstancedScatter>(FDASceneryCells::CellCenter(Cell.Key, CellSize), FRotator::ZeroRotator);
				if (!Chunk)
				{
					continue;
				}
				Chunk->SetActorLabel(FDASceneryCells::CellLabel(Label, Cell.Key));
				Chunk->SetFolderPath(TEXT("Scenery"));
			}
			Chunk->AddInstances(Mesh, Materials, Cell.Value, bCollision, static_cast<float>(Component->InstanceEndCullDistance));
		}
	}

	int32 Placed = 0;
	for (const TPair<FIntPoint, ADAInstancedScatter*>& Chunk : Chunks)
	{
		if (Chunk.Value)
		{
			TInlineComponentArray<UInstancedStaticMeshComponent*> ChunkComponents(Chunk.Value);
			for (const UInstancedStaticMeshComponent* Component : ChunkComponents)
			{
				Placed += Component->GetInstanceCount();
			}
		}
	}

	if (Placed != Expected || Placed == 0)
	{
		if (Placed != Expected)
		{
			UE_LOG(LogDAWorldStreaming, Error, TEXT("%s: %d of %d instances reached the chunks; left as it was"), *Label, Placed, Expected);
		}
		for (const TPair<FIntPoint, ADAInstancedScatter*>& Chunk : Chunks)
		{
			if (Chunk.Value)
			{
				World->EditorDestroyActor(Chunk.Value, true);
			}
		}
		return 0;
	}

	World->EditorDestroyActor(Scatter, true);
	UE_LOG(LogDAWorldStreaming, Display, TEXT("%s: %d instances in %d chunks"), *Label, Placed, Chunks.Num());
	return Chunks.Num();
#else
	return 0;
#endif
}

bool UDAWorldStreamingLibrary::ApplyStreamingRule(AActor* Actor)
{
#if WITH_EDITOR
	if (!Actor || Actor->IsA<AWorldPartitionHLOD>())
	{
		return false;
	}

	const DAWorldStreaming::FRule Rule = DAWorldStreaming::GetRule(*Actor);
	bool bChanged = false;

	// Unchanged actors are left alone, so that their files are not saved again.
	if (Actor->GetIsSpatiallyLoaded() != Rule.bStreams && Actor->CanChangeIsSpatiallyLoadedFlag())
	{
		Actor->Modify();
		Actor->SetIsSpatiallyLoaded(Rule.bStreams);
		bChanged = true;
	}
	if (Actor->IsA<ADAInstancedScatter>())
	{
		UHLODLayer* Layer = Rule.Layer ? DAWorldStreaming::FindLayer(Actor->GetWorld(), *Rule.Layer) : nullptr;
		const bool bDistant = Layer != nullptr;
		if (Actor->GetHLODLayer() != Layer || Actor->bEnableAutoLODGeneration != bDistant)
		{
			Actor->Modify();
			Actor->SetHLODLayer(Layer);
			Actor->bEnableAutoLODGeneration = bDistant;
			bChanged = true;
		}
	}
	return bChanged;
#else
	return false;
#endif
}

bool UDAWorldStreamingLibrary::ApplyGrid(UWorld* World, const FString& LayerFolder)
{
#if WITH_EDITOR
	using namespace DAWorldStreaming;

	UWorldPartitionRuntimeHashSet* HashSet = GetHashSet(World);
	FName MainName;
	URuntimePartitionLHGrid* MainGrid = HashSet ? GetMainGrid(*HashSet, MainName) : nullptr;
	const UDAWorldStreamingSettings* Settings = GetDefault<UDAWorldStreamingSettings>();
	if (!MainGrid || !SetGrid(*MainGrid, Settings->CellSizeMeters, Settings->LoadingRangeMeters))
	{
		UE_LOG(LogDAWorldStreaming, Error, TEXT("The level has no World Partition grid of the expected kind (runtime hash set with an LH grid)"));
		return false;
	}
	HashSet->Modify();
	HashSet->OnRuntimePartitionChanged(MainGrid);

	TArray<const UHLODLayer*> Layers;
	for (const FDADistantSceneryLayer& Rule : Settings->DistantLayers)
	{
		if (!Rule.Name.IsNone())
		{
			Layers.Add(FindOrCreateLayer(Rule, LayerFolder));
		}
	}

	// Converting a map gives it the engine's example layers; ours replace them.
	for (const FName& SetupName : HashSet->GetHLODSetupNames(MainName))
	{
		FText Reason;
		if (SetupName == DistantSetupName)
		{
			continue;
		}
		if (HashSet->CanRemoveHLODSetup(MainName, SetupName, Reason))
		{
			HashSet->RemoveHLODSetup(MainName, SetupName);
		}
		else
		{
			HashSet->SetHLODSetupLayers(MainName, SetupName, {});
		}
	}
	FText Reason;
	if (!HashSet->HasHLODSetup(MainName, DistantSetupName, Reason) && !HashSet->AddHLODSetup(MainName, DistantSetupName))
	{
		UE_LOG(LogDAWorldStreaming, Error, TEXT("Could not add the grid for distant scenery"));
		return false;
	}
	URuntimePartitionLHGrid* DistantGrid = Cast<URuntimePartitionLHGrid>(HashSet->GetHLODSetupPartition(MainName, DistantSetupName));
	if (!DistantGrid || !SetGrid(*DistantGrid, Settings->DistantCellSizeMeters, Settings->DistantRangeMeters))
	{
		return false;
	}

	// No default layer: only scenery that the settings name gets a distant version.
	UWorldPartition* Partition = World->GetWorldPartition();
	Partition->Modify();
	Partition->SetDefaultHLODLayer(nullptr);
	return HashSet->SetHLODSetupLayers(MainName, DistantSetupName, Layers);
#else
	return false;
#endif
}

TArray<FString> UDAWorldStreamingLibrary::FindProblems(UWorld* World)
{
	TArray<FString> Problems;
#if WITH_EDITOR
	using namespace DAWorldStreaming;

	const UDAWorldStreamingSettings* Settings = GetDefault<UDAWorldStreamingSettings>();
	const UWorldPartitionRuntimeHashSet* HashSet = GetHashSet(World);
	FName MainName;
	const URuntimePartitionLHGrid* MainGrid = HashSet ? GetMainGrid(*HashSet, MainName) : nullptr;
	if (!MainGrid)
	{
		Problems.Add(TEXT("the level does not use World Partition, or not with the expected grid"));
		return Problems;
	}
	if (!HasGrid(*MainGrid, Settings->CellSizeMeters, Settings->LoadingRangeMeters))
	{
		Problems.Add(TEXT("the chunk size or loading range differs from the settings"));
	}
	const URuntimePartitionLHGrid* DistantGrid = Cast<URuntimePartitionLHGrid>(HashSet->GetHLODSetupPartition(MainName, DistantSetupName));
	if (!DistantGrid || !HasGrid(*DistantGrid, Settings->DistantCellSizeMeters, Settings->DistantRangeMeters))
	{
		Problems.Add(TEXT("the distant scenery grid is missing or differs from the settings"));
	}
	for (const FDADistantSceneryLayer& Rule : Settings->DistantLayers)
	{
		const UHLODLayer* Layer = Rule.Name.IsNone() ? nullptr : FindLayer(World, Rule);
		if (!Layer)
		{
			Problems.Add(FString::Printf(TEXT("distant layer '%s' is not in the level"), *Rule.Name.ToString()));
		}
		else if (!Layer->GetHLODBuilderSettings())
		{
			Problems.Add(FString::Printf(TEXT("distant layer '%s' has no build settings: is the World Partition HLOD Utilities plugin on?"), *Rule.Name.ToString()));
		}
	}

	int32 Whole = 0;
	int32 WrongRule = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		const AActor& Actor = **It;
		if (Actor.IsA<AWorldPartitionHLOD>())
		{
			continue;
		}
		const FString Label = Actor.GetActorLabel();
		if (Actor.IsA<ADAInstancedScatter>() && !FDASceneryCells::IsCellLabel(Label) && !Settings->IsAlwaysLoaded(Label))
		{
			++Whole;
		}
		if (Actor.CanChangeIsSpatiallyLoadedFlag() && Actor.GetIsSpatiallyLoaded() != GetRule(Actor).bStreams)
		{
			++WrongRule;
		}
	}
	if (Whole > 0)
	{
		Problems.Add(FString::Printf(TEXT("%d scenery actors are not cut into chunks"), Whole));
	}
	if (WrongRule > 0)
	{
		Problems.Add(FString::Printf(TEXT("%d actors stream that should stay loaded, or the other way round"), WrongRule));
	}
#endif
	return Problems;
}
