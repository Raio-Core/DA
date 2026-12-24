// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Settlements/DASettlement.h"
#include "Components/SceneComponent.h"
#include "DALivelihoods.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulationSubsystem.h"
#include "Farming/DAFarmSubsystem.h"
#include "Engine/World.h"
#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Towns/DATownSettings.h"
#include "Towns/DATownSubsystem.h"

TArray<FVector> FDASettlementPlanner::PlanHomes(const FVector& Centre, float Radius, int32 Count, uint64 Seed)
{
	TArray<FVector> Homes;
	uint64 State = Seed ? Seed : 0x9E3779B97F4A7C15ull;
	auto Next = [&State]()
	{
		// SplitMix64: cheap and good enough for scattering houses.
		State += 0x9E3779B97F4A7C15ull;
		uint64 Z = State;
		Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
		Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
		return Z ^ (Z >> 31);
	};
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const double Angle = (static_cast<double>(Next() & 0xFFFFFF) / 16777216.0) * UE_DOUBLE_TWO_PI;
		// Houses cluster towards the middle but spread to the edge.
		const double Distance = Radius * (0.15 + 0.85 * FMath::Sqrt(static_cast<double>(Next() & 0xFFFFFF) / 16777216.0));
		Homes.Add(Centre + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0));
	}
	return Homes;
}

uint64 FDASettlementPlanner::HomeSeed(FName SettlementRegion, FName SettlementFaction)
{
	return GetTypeHash(SettlementRegion) ^ (static_cast<uint64>(GetTypeHash(SettlementFaction)) << 32);
}

void FDASettlementPlanner::PlanFarm(FName SettlementRegion, const FVector& Centre, const TArray<FVector>& Homes, float FieldsPerResident, int32 HomesPerHenRun,
	TArray<FDAFarmPlot>& OutPlots, TArray<FDAAnimalPen>& OutPens)
{
	static const FName Crops[] = {TEXT("Crop_Wheat"), TEXT("Crop_Turnip"), TEXT("Crop_Cabbage")};
	const int32 NumFields = Homes.IsEmpty() ? 0 : FMath::Max(1, FMath::CeilToInt(Homes.Num() * FMath::Max(0.f, FieldsPerResident)));
	for (int32 Index = 0; Index < NumFields; ++Index)
	{
		FDAFarmPlot& Plot = OutPlots.AddDefaulted_GetRef();
		Plot.Key = FName(*FString::Printf(TEXT("%s_Field%02d"), *SettlementRegion.ToString(), Index));
		Plot.Ownership = EDAFarmOwnership::Village;
		Plot.Region = SettlementRegion;
		// Strips in rows of ten east of the centre, inside every field hand's work radius.
		Plot.Location = Centre + FVector(1500.0 + 300.0 * (Index / 10), -1350.0 + 300.0 * (Index % 10), 0.0);
		Plot.CropId = Crops[Index % UE_ARRAY_COUNT(Crops)];
	}
	const int32 Step = FMath::Max(1, HomesPerHenRun);
	for (int32 Index = 0; Index < Homes.Num(); Index += Step)
	{
		FDAAnimalPen& Pen = OutPens.AddDefaulted_GetRef();
		Pen.Key = FName(*FString::Printf(TEXT("%s_HenRun%02d"), *SettlementRegion.ToString(), Index / Step));
		Pen.Ownership = EDAFarmOwnership::Household;
		Pen.Region = SettlementRegion;
		Pen.Location = Homes[Index];
		Pen.Capacity = 8;
		// A full trough (three feed points a hen), to last the founders' hens until the first turnips come in.
		Pen.Feed = 12.f;
		for (int32 Hen = 0; Hen < 4; ++Hen)
		{
			FDAFarmAnimal& Animal = Pen.Animals.AddDefaulted_GetRef();
			Animal.Kind = TEXT("Chicken");
			Animal.AgeSimHours = 24.f * 10.f;
		}
	}
}

void FDASettlementPlanner::PlanWorkings(FName SettlementRegion, const FVector& Centre, const TArray<FDASettlementRole>& Roles, TArray<FDAFarmPlot>& OutPlots)
{
	auto Founds = [&Roles](const TCHAR* RoleName)
	{
		int32 Count = 0;
		for (const FDASettlementRole& Founder : Roles)
		{
			Count += Founder.Role == FName(RoleName) ? FMath::Max(0, Founder.Count) : 0;
		}
		return Count;
	};
	// The fields come first: a settlement short of hands (a hold of soldiers, a hamlet) keeps them all on food, and its
	// smith buys ore from players. The year test found a hold's two labourers at the seam enough to starve it in winter.
	if (Founds(TEXT("Labourer")) + Founds(TEXT("Farmer")) < MinFieldHandsForWorkings)
	{
		return;
	}
	auto AddWorking = [&](const TCHAR* KeySuffix, const TCHAR* WorkingCrop, const FVector& FromCentre)
	{
		FDAFarmPlot& Working = OutPlots.AddDefaulted_GetRef();
		Working.Key = FName(*FString::Printf(TEXT("%s_%s"), *SettlementRegion.ToString(), KeySuffix));
		Working.Ownership = EDAFarmOwnership::Village;
		Working.Region = SettlementRegion;
		// West of the centre, away from the field strips, inside every field hand's work radius.
		Working.Location = Centre + FromCentre;
		Working.CropId = WorkingCrop;
	};
	if (Founds(TEXT("Smith")) > 0)
	{
		AddWorking(TEXT("OreSeam"), TEXT("Working_IronSeam"), FVector(-1800.0, -400.0, 0.0));
	}
	if (Founds(TEXT("Carpenter")) > 0)
	{
		AddWorking(TEXT("Woodlot"), TEXT("Working_Woodlot"), FVector(-1800.0, 400.0, 0.0));
	}
}

ADASettlement::ADASettlement()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Roles = {
		FDASettlementRole(TEXT("Carpenter"), 1),
		FDASettlementRole(TEXT("Smith"), 1),
		FDASettlementRole(TEXT("Tanner"), 1),
		FDASettlementRole(TEXT("Cook"), 1),
		FDASettlementRole(TEXT("Labourer"), 3),
		FDASettlementRole(TEXT("Farmer"), 2),
		FDASettlementRole(TEXT("Soldier"), 6),
	};
}

void ADASettlement::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		if (UDATownSubsystem* Towns = UDATownSubsystem::Get(this))
		{
			Towns->RegisterTown(Region, FactionId, Land);
		}
		if (UDASimulationNpcProxySubsystem* Bodies = UDASimulationNpcProxySubsystem::Get(this))
		{
			const FTransform& Xf = GetActorTransform();
			FDANpcRegionPlaces Places;
			Places.WorkCentre = Xf.TransformPosition(WorkArea);
			Places.WorkRadius = WorkAreaRadius;
			Places.MarketCentre = Xf.TransformPosition(MarketArea);
			Places.MarketRadius = MarketAreaRadius;
			Places.TavernCentre = Xf.TransformPosition(TavernArea);
			Places.TavernRadius = TavernAreaRadius;
			Places.PrayerCentre = Xf.TransformPosition(PrayerArea);
			Places.PrayerRadius = PrayerAreaRadius;
			Places.FestivalCentre = Xf.TransformPosition(FestivalArea);
			Places.FestivalRadius = FestivalAreaRadius;
			Places.WanderCentre = GetActorLocation();
			Places.WanderRadius = Radius * WanderRadiusFraction;
			Bodies->SetRegionPlaces(Region, Places);
		}
		if (bPlanFarm)
		{
			if (UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this))
			{
				// The same homes SeedIfEmpty founds into, so each hen run sits by a house. Registering again after a load
				// keeps each site's saved crop and animals.
				int32 Total = 0;
				for (const FDASettlementRole& Entry : Roles)
				{
					Total += FMath::Max(0, Entry.Count);
				}
				TArray<FDAFarmPlot> Plots;
				TArray<FDAAnimalPen> Pens;
				FDASettlementPlanner::PlanFarm(Region, GetActorLocation(),
					FDASettlementPlanner::PlanHomes(GetActorLocation(), Radius, Total, FDASettlementPlanner::HomeSeed(Region, FactionId)),
					FieldsPerResident, HomesPerHenRun, Plots, Pens);
				for (const FDAFarmPlot& Plot : Plots)
				{
					Farms->RegisterPlot(Plot);
				}
				for (const FDAAnimalPen& Pen : Pens)
				{
					Farms->RegisterPen(Pen);
				}
			}
		}
		if (bPlanWorkings)
		{
			if (UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this))
			{
				TArray<FDAFarmPlot> Workings;
				FDASettlementPlanner::PlanWorkings(Region, GetActorLocation(), Roles, Workings);
				for (const FDAFarmPlot& Plot : Workings)
				{
					Farms->RegisterPlot(Plot);
				}
			}
		}
		GetWorldTimerManager().SetTimer(SeedTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { SeedIfEmpty(); }), FMath::Max(0.01f, SeedDelaySeconds), false);
	}
}

int32 ADASettlement::GetFoundingBuildings() const
{
	if (FoundingBuildings > 0)
	{
		return FoundingBuildings;
	}
	int32 Founders = 0;
	for (const FDASettlementRole& Entry : Roles)
	{
		Founders += FMath::Max(0, Entry.Count);
	}
	return Founders;
}

int32 ADASettlement::SeedIfEmpty(bool bEvenIfFounded)
{
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!HasAuthority() || !Sim || !Sim->IsSimulationRunning() || Region.IsNone())
	{
		return 0;
	}
	UDATownSubsystem* Towns = UDATownSubsystem::Get(this);
	// The dead count too: a world saved before the town ledger existed still remembers its towns by their graves.
	bool bEverSettled = Towns && Towns->GetLedger().IsFounded(Region);
	for (const FDANpcRecord& Npc : Sim->GetSimulation().GetNpcs())
	{
		if (Npc.HomeRegion == Region)
		{
			if (Npc.IsAlive())
			{
				return 0; // People live here already.
			}
			bEverSettled = true;
		}
	}
	if (bEverSettled && !bEvenIfFounded && !GetDefault<UDATownSettings>()->bRefillEmptyTowns)
	{
		UE_LOG(LogDALivelihoods, Log, TEXT("%s: %s was settled before and has emptied; it stays empty"), *GetName(), *Region.ToString());
		return 0;
	}

	int32 Total = 0;
	for (const FDASettlementRole& Entry : Roles)
	{
		Total += FMath::Max(0, Entry.Count);
	}
	const TArray<FVector> Homes = FDASettlementPlanner::PlanHomes(GetActorLocation(), Radius, Total, FDASettlementPlanner::HomeSeed(Region, FactionId));

	int32 Added = 0;
	int32 HomeIndex = 0;
	for (const FDASettlementRole& Entry : Roles)
	{
		const FName ArchetypeId = DANpcArchetypePresets::MakeId(FactionId, Entry.Role);
		if (!Sim->FindArchetype(ArchetypeId))
		{
			UE_LOG(LogDALivelihoods, Warning, TEXT("%s: no archetype %s; skipped %d %s"), *GetName(), *ArchetypeId.ToString(), Entry.Count, *Entry.Role.ToString());
			HomeIndex += FMath::Max(0, Entry.Count);
			continue;
		}
		for (int32 N = 0; N < Entry.Count; ++N)
		{
			FDANpcSpawnParams Params;
			Params.ArchetypeId = ArchetypeId;
			Params.RoutineId = Entry.RoutineId;
			Params.HomeRegion = Region;
			Params.HomeLocation = Homes.IsValidIndex(HomeIndex) ? Homes[HomeIndex] : GetActorLocation();
			++HomeIndex;
			if (Sim->AddNpc(Params).IsValid())
			{
				++Added;
			}
		}
	}
	if (Towns && Added > 0)
	{
		Towns->MarkFounded(Region, Added);
	}
	UE_LOG(LogDALivelihoods, Log, TEXT("%s founded %s (%s): %d NPC(s)"), *GetName(), *Region.ToString(), *FactionId.ToString(), Added);
	return Added;
}

ADASettlement* ADASettlement::FindByRegion(const UObject* WorldContextObject, FName InRegion)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ADASettlement> It(World); It; ++It)
	{
		if (It->Region == InRegion)
		{
			return *It;
		}
	}
	return nullptr;
}

ADASettlement* ADASettlement::FindNearest(const UObject* WorldContextObject, const FVector& Location)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	ADASettlement* Best = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	if (World)
	{
		for (TActorIterator<ADASettlement> It(World); It; ++It)
		{
			const double DistSq = FVector::DistSquared(It->GetActorLocation(), Location);
			if (DistSq < BestDistSq)
			{
				Best = *It;
				BestDistSq = DistSq;
			}
		}
	}
	return Best;
}
