// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DATownGrowthSubsystem.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/PrimitiveComponent.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "DAStructureSubsystem.h"
#include "DAStructureTypes.h"
#include "Dom/JsonObject.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Farming/DAFarmSubsystem.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Settlements/DASettlement.h"
#include "Towns/DATownLedger.h"
#include "Towns/DATownSettings.h"
#include "Towns/DATownSubsystem.h"

namespace DATownGrowthPrivate
{
	constexpr double SecondsPerDay = 86400.0;
	/** Half a field strip: FDASettlementPlanner::PlanFarm sets them 3 m apart. */
	const FVector2D FieldHalfExtent(150.0, 150.0);

	/** Solid to someone walking. Leaves out zones and triggers, which cover whole towns. */
	bool IsSolid(const UPrimitiveComponent* Component)
	{
		return Component && Component->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
	}

	EDATownPlotStage ToStage(EDAStructureState State)
	{
		switch (State)
		{
		case EDAStructureState::Staked:   return EDATownPlotStage::Staked;
		case EDAStructureState::Building: return EDATownPlotStage::Building;
		case EDAStructureState::Standing: return EDATownPlotStage::Standing;
		case EDAStructureState::Derelict: return EDATownPlotStage::Derelict;
		case EDAStructureState::Ruined:   return EDATownPlotStage::Ruined;
		}
		return EDATownPlotStage::Ruined;
	}
}

UDATownGrowthSubsystem* UDATownGrowthSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDATownGrowthSubsystem>() : nullptr;
}

bool UDATownGrowthSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDATownGrowthSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (UDAStructureSubsystem* Structures = UDAStructureSubsystem::GetServer(this))
	{
		// The simulation's clock is saved with the world, so a boarded-up house keeps its age through a restart.
		TWeakObjectPtr<UWorld> WeakWorld(&InWorld);
		Structures->SetWorldClock([WeakWorld]() { return DALivelihoodTime::GetWorldHours(WeakWorld.Get()) * 3600.0; });
	}
	if (GetDefault<UDATownSettings>()->bTownsBuild)
	{
		LoadRoads();
		if (UDATownSubsystem* Towns = UDATownSubsystem::Get(this))
		{
			Towns->OnTownsCounted.AddUObject(this, &UDATownGrowthSubsystem::HandleTownsCounted);
		}
	}
}

void UDATownGrowthSubsystem::LoadRoads()
{
	RoadsByRegion.Reset();
	FString Text;
	TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/World/sundered_reach_sites.json")))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{
		UE_LOG(LogDALivelihoods, Log, TEXT("Town growth: no road plan to read; new houses will not avoid roads"));
		return;
	}
	const TArray<TSharedPtr<FJsonValue>>* Sites = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Roads = nullptr;
	if (!Root->TryGetArrayField(TEXT("sites"), Sites) || !Root->TryGetArrayField(TEXT("roads"), Roads))
	{
		return;
	}
	TMap<FString, FVector2D> Places;
	for (const TSharedPtr<FJsonValue>& Value : *Sites)
	{
		const TSharedPtr<FJsonObject>* Site = nullptr;
		FString Id;
		FVector2D Place = FVector2D::ZeroVector;
		if (Value.IsValid() && Value->TryGetObject(Site) && (*Site)->TryGetStringField(TEXT("id"), Id)
			&& (*Site)->TryGetNumberField(TEXT("x"), Place.X) && (*Site)->TryGetNumberField(TEXT("y"), Place.Y))
		{
			Places.Add(Id, Place);
		}
	}
	for (const TSharedPtr<FJsonValue>& Value : *Roads)
	{
		const TSharedPtr<FJsonObject>* Road = nullptr;
		FString From, To;
		if (!Value.IsValid() || !Value->TryGetObject(Road) || !(*Road)->TryGetStringField(TEXT("from"), From) || !(*Road)->TryGetStringField(TEXT("to"), To))
		{
			continue;
		}
		const FVector2D* Start = Places.Find(From);
		const FVector2D* End = Places.Find(To);
		if (Start && End)
		{
			RoadsByRegion.FindOrAdd(FName(*(TEXT("Region_") + From))).Add(*End - *Start);
			RoadsByRegion.FindOrAdd(FName(*(TEXT("Region_") + To))).Add(*Start - *End);
		}
	}
}

void UDATownGrowthSubsystem::KeepFieldsClear(const ADASettlement& Settlement) const
{
	UDAStructureSubsystem* Structures = UDAStructureSubsystem::GetServer(this);
	if (!Structures)
	{
		return;
	}
	const FName TownRegion = Settlement.GetRegion();
	const float Market = FMath::Max(100.f, Settlement.GetMarketAreaRadius());
	Structures->RegisterKeepClear(FName(*(TownRegion.ToString() + TEXT("_Market"))), FTransform(Settlement.GetMarketLocation()), FVector2D(Market, Market));
	if (const UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this))
	{
		for (const FDAFarmPlot& Field : Farms->GetFarms().GetPlots())
		{
			if (Field.Region == TownRegion)
			{
				Structures->RegisterKeepClear(Field.Key, FTransform(Field.Location), DATownGrowthPrivate::FieldHalfExtent);
			}
		}
	}
}

bool UDATownGrowthSubsystem::FindBuildingGround(const FDATownPlotSite& Site, FTransform& OutTransform) const
{
	const UWorld* World = GetWorld();
	const UDAStructureSubsystem* Structures = UDAStructureSubsystem::GetServer(this);
	const UDATownSettings* Settings = GetDefault<UDATownSettings>();
	const FVector2D HalfExtent = Settings->PlotRules.PlotHalfExtent;
	const FRotator Facing(0.0, Site.Yaw, 0.0);
	if (!World || !Structures || Site.bOnRoad || !Structures->IsFootprintClear(FTransform(Facing, Site.Location), HalfExtent))
	{
		return false;
	}

	const FCollisionObjectQueryParams StaticOnly(ECC_WorldStatic);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(DATownPlot), false);
	double Lowest = TNumericLimits<double>::Max();
	double Highest = -TNumericLimits<double>::Max();
	const FVector2D Points[] = {FVector2D(0.0, 0.0), FVector2D(1.0, 1.0), FVector2D(1.0, -1.0), FVector2D(-1.0, 1.0), FVector2D(-1.0, -1.0)};
	for (const FVector2D& Point : Points)
	{
		const FVector Spot = Site.Location + Facing.RotateVector(FVector(Point.X * HalfExtent.X, Point.Y * HalfExtent.Y, 0.0));
		TArray<FHitResult> Hits;
		World->LineTraceMultiByObjectType(Hits, Spot + FVector(0.0, 0.0, 5000.0), Spot - FVector(0.0, 0.0, 5000.0), StaticOnly, Query);
		// The lowest thing hit is the ground; anything above it is a roof or a branch.
		double Ground = TNumericLimits<double>::Max();
		bool bFound = false;
		for (const FHitResult& Hit : Hits)
		{
			if (DATownGrowthPrivate::IsSolid(Hit.GetComponent()))
			{
				Ground = FMath::Min(Ground, static_cast<double>(Hit.ImpactPoint.Z));
				bFound = true;
			}
		}
		if (!bFound)
		{
			return false;
		}
		Lowest = FMath::Min(Lowest, Ground);
		Highest = FMath::Max(Highest, Ground);
	}
	if (Highest - Lowest > Settings->MaxPlotSlope)
	{
		return false;
	}

	// Set at the highest corner: the footing reaches down, but a floor must not be under the grass.
	const FVector Base(Site.Location.X, Site.Location.Y, Highest);
	const FCollisionShape Room = FCollisionShape::MakeBox(FVector(HalfExtent.X, HalfExtent.Y, 200.0));
	TArray<FOverlapResult> InTheWay;
	World->OverlapMultiByObjectType(InTheWay, Base + FVector(0.0, 0.0, 240.0), Facing.Quaternion(), StaticOnly, Room, Query);
	for (const FOverlapResult& Overlap : InTheWay)
	{
		if (DATownGrowthPrivate::IsSolid(Overlap.GetComponent()))
		{
			return false;
		}
	}
	OutTransform = FTransform(Facing, Base);
	return true;
}

int32 UDATownGrowthSubsystem::RunDays(const ADASettlement& Settlement, const FDATownState& Town, int32 Days)
{
	UDAStructureSubsystem* Structures = UDAStructureSubsystem::GetServer(this);
	if (!Structures || !Structures->IsReady())
	{
		return -1;
	}
	const FDATownPlotRules& Rules = GetDefault<UDATownSettings>()->PlotRules;
	const FName TownRegion = Settlement.GetRegion();
	const int32 NumPlaced = Settlement.GetFoundingBuildings();
	const TArray<FDATownPlotSite> Sites = FDATownPlotPlanner::PlanSites(TownRegion, Settlement.GetActorLocation(), Settlement.GetRadius(), RoadsByRegion.FindRef(TownRegion), Rules);
	KeepFieldsClear(Settlement);

	/** Day of this run on which a plot last changed, so days run in one go still age it. */
	TMap<int32, int32> ChangedOn;
	int32 NumSteps = 0;
	for (int32 Day = 0; Day < Days; ++Day)
	{
		// The houses placed in the level come first: they count, and are never touched.
		TArray<FDATownPlotView> Plots;
		for (int32 Index = 0; Index < NumPlaced; ++Index)
		{
			FDATownPlotView& Placed = Plots.AddDefaulted_GetRef();
			Placed.Stage = EDATownPlotStage::Standing;
			Placed.Progress = 1.f;
			Placed.bProtected = true;
		}
		FTransform FreeGround;
		bool bFoundGround = false;
		TArray<FDAStructureId> Ids;
		for (int32 Index = 0; Index < Sites.Num(); ++Index)
		{
			FDATownPlotView& Plot = Plots.AddDefaulted_GetRef();
			FDAStructureId& Id = Ids.AddDefaulted_GetRef();
			FDAStructureView View;
			if (Structures->FindByKey(Sites[Index].Key, View))
			{
				Id = View.Id;
				Plot.Stage = DATownGrowthPrivate::ToStage(View.State);
				Plot.Progress = View.Progress;
				Plot.bProtected = View.Request.bProtected;
				Plot.DaysInStage = FMath::Max(0.0, (Structures->GetWorldSeconds() - View.StateChangedAt) / DATownGrowthPrivate::SecondsPerDay)
					+ (Day - ChangedOn.FindRef(Index));
			}
			else if (!bFoundGround && FindBuildingGround(Sites[Index], FreeGround))
			{
				bFoundGround = true;
			}
			else
			{
				// Not buildable, or not needed: a town stakes out only the nearest free plot, one a day.
				Plot.bProtected = true;
			}
		}

		for (const FDATownPlotAction& Action : FDATownPlotPlanner::PlanDay(Town, NumPlaced, Plots, Rules))
		{
			const int32 Index = Action.Plot - NumPlaced;
			if (!Sites.IsValidIndex(Index))
			{
				continue;
			}
			EDAStructureResult Result = EDAStructureResult::BadRequest;
			switch (Action.Step)
			{
			case EDATownPlotStep::Stake:
			{
				FDAStructureRequest Request;
				Request.CallerKey = Sites[Index].Key;
				Request.Purpose = TEXT("Home");
				Request.Region = TownRegion;
				Request.OwnerKind = EDAStructureOwnerKind::Town;
				Request.OwnerKey = TownRegion.ToString();
				Request.Transform = FreeGround;
				Request.PlotHalfExtent = Rules.PlotHalfExtent;
				Request.Seed = FCrc::StrCrc32(*Request.CallerKey.ToString());
				Result = Structures->RequestStructure(Request, Ids[Index]);
				break;
			}
			case EDATownPlotStep::Build:
				Result = Structures->SetProgress(Ids[Index], Action.Progress);
				break;
			case EDATownPlotStep::Unstake:
			case EDATownPlotStep::Clear:
				Result = Structures->ClearStructure(Ids[Index]);
				break;
			case EDATownPlotStep::Abandon:
				Result = Structures->SetState(Ids[Index], EDAStructureState::Derelict);
				break;
			case EDATownPlotStep::Reoccupy:
				Result = Structures->SetState(Ids[Index], Plots[Action.Plot].Progress >= 1.f ? EDAStructureState::Standing : EDAStructureState::Building);
				break;
			case EDATownPlotStep::Collapse:
				Result = Structures->SetState(Ids[Index], EDAStructureState::Ruined);
				break;
			}
			if (Result == EDAStructureResult::Ok)
			{
				ChangedOn.Add(Index, Day);
				++NumSteps;
			}
			else
			{
				UE_LOG(LogDALivelihoods, Warning, TEXT("Town growth: %s step %d refused (%d)"), *Sites[Index].Key.ToString(),
					static_cast<int32>(Action.Step), static_cast<int32>(Result));
			}
		}
	}
	return NumSteps;
}

TMap<EDATownPlotStage, int32> UDATownGrowthSubsystem::CountBuildings(FName TownRegion) const
{
	TMap<EDATownPlotStage, int32> Out;
	if (const UDAStructureSubsystem* Structures = UDAStructureSubsystem::GetServer(this))
	{
		TArray<FDAStructureView> Views;
		Structures->GetInRegion(TownRegion, Views);
		for (const FDAStructureView& View : Views)
		{
			if (View.Request.OwnerKind == EDAStructureOwnerKind::Town)
			{
				++Out.FindOrAdd(DATownGrowthPrivate::ToStage(View.State));
			}
		}
	}
	return Out;
}

void UDATownGrowthSubsystem::HandleTownsCounted(const FDATownLedger& Ledger)
{
	int32 NumSteps = 0;
	for (TActorIterator<ADASettlement> It(GetWorld()); It; ++It)
	{
		if (const FDATownState* Town = Ledger.Find(It->GetRegion()))
		{
			NumSteps += FMath::Max(0, RunDays(**It, *Town, 1));
		}
	}
	UE_LOG(LogDALivelihoods, Log, TEXT("Town growth: %d building steps today"), NumSteps);
}
