// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Settlements/DASettlement.h"
#include "Components/SceneComponent.h"
#include "DALivelihoods.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulationSubsystem.h"
#include "Engine/World.h"
#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "EngineUtils.h"
#include "TimerManager.h"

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
		if (UDASimulationNpcProxySubsystem* Bodies = UDASimulationNpcProxySubsystem::Get(this))
		{
			const FTransform& Xf = GetActorTransform();
			FDANpcRegionPlaces Places;
			Places.WorkCentre = Xf.TransformPosition(WorkArea);
			Places.WorkRadius = WorkAreaRadius;
			Places.MarketCentre = Xf.TransformPosition(MarketArea);
			Places.MarketRadius = MarketAreaRadius;
			Places.WanderCentre = GetActorLocation();
			Places.WanderRadius = Radius * WanderRadiusFraction;
			Bodies->SetRegionPlaces(Region, Places);
		}
		GetWorldTimerManager().SetTimer(SeedTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { SeedIfEmpty(); }), FMath::Max(0.01f, SeedDelaySeconds), false);
	}
}

int32 ADASettlement::SeedIfEmpty()
{
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!HasAuthority() || !Sim || !Sim->IsSimulationRunning() || Region.IsNone())
	{
		return 0;
	}
	for (const FDANpcRecord& Npc : Sim->GetSimulation().GetNpcs())
	{
		if (Npc.IsAlive() && Npc.HomeRegion == Region)
		{
			return 0; // People live here already.
		}
	}

	int32 Total = 0;
	for (const FDASettlementRole& Entry : Roles)
	{
		Total += FMath::Max(0, Entry.Count);
	}
	const TArray<FVector> Homes = FDASettlementPlanner::PlanHomes(GetActorLocation(), Radius, Total, GetTypeHash(Region) ^ (static_cast<uint64>(GetTypeHash(FactionId)) << 32));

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
			Params.HomeRegion = Region;
			Params.HomeLocation = Homes.IsValidIndex(HomeIndex) ? Homes[HomeIndex] : GetActorLocation();
			++HomeIndex;
			if (Sim->AddNpc(Params).IsValid())
			{
				++Added;
			}
		}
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
