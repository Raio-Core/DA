// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "Performance/DAServerStats.h"
#include "DANpcSimulationSubsystem.h"
#include "DASimulation.h"
#include "DASimulationSettings.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "SimulationNpc/DASimulationNpc.h"

DECLARE_CYCLE_STAT(TEXT("NPC bodies: relevance check"), STAT_DANpcBodyRelevance, STATGROUP_DAServer);

UDASimulationNpcProxySubsystem* UDASimulationNpcProxySubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDASimulationNpcProxySubsystem>() : nullptr;
}

bool UDASimulationNpcProxySubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	// Net mode is not known yet; OnWorldBeginPlay checks authority.
	const UWorld* World = Cast<UWorld>(Outer);
	return Super::ShouldCreateSubsystem(Outer) && World && World->IsGameWorld();
}

void UDASimulationNpcProxySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}
	if (!GetDefault<UDASimulationSettings>()->bNpcBodiesEnabled)
	{
		UE_LOG(LogDASimulation, Log, TEXT("NPC bodies are turned off in Project Settings."));
		return;
	}
	if (SimulationNpcClass.IsNull())
	{
		LoadedClass = ADASimulationNpc::StaticClass();
	}
	else
	{
		LoadedClass = SimulationNpcClass.LoadSynchronous();
		if (!LoadedClass)
		{
			UE_LOG(LogDASimulation, Warning, TEXT("NPC bodies: %s did not load; using ADASimulationNpc."), *SimulationNpcClass.ToString());
			LoadedClass = ADASimulationNpc::StaticClass();
		}
	}
	UE_LOG(LogDASimulation, Log, TEXT("NPC bodies on: %s within %.0f cm of a player, at most %d."), *LoadedClass->GetName(), RelevanceRadius, MaxProxies);
}

void UDASimulationNpcProxySubsystem::Deinitialize()
{
	// The world is going away and takes the actors with it.
	ActiveProxies.Reset();
	HeldBodies.Reset();
	RegionPlaces.Reset();
	Gatherings.Reset();
	LoadedClass = nullptr;
	Super::Deinitialize();
}

bool UDASimulationNpcProxySubsystem::IsTickable() const
{
	return LoadedClass != nullptr;
}

TStatId UDASimulationNpcProxySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDASimulationNpcProxySubsystem, STATGROUP_Tickables);
}

void UDASimulationNpcProxySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	SecondsSinceCheck += DeltaTime;
	if (SecondsSinceCheck >= RelevanceCheckInterval)
	{
		SecondsSinceCheck = 0.f;
		UpdateRelevance();
	}
}

void UDASimulationNpcProxySubsystem::UpdateRelevance()
{
	DA_SERVER_SCOPE(STAT_DANpcBodyRelevance, NpcBodyRelevance);
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Sim || !Sim->IsSimulationRunning())
	{
		return;
	}
	TArray<FVector> Viewers;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr)
		{
			Viewers.Add(Pawn->GetActorLocation());
		}
	}

	// Remove first, so the freed places can be used below.
	const double KeepSquared = FMath::Square(static_cast<double>(FMath::Max(RelevanceRadius, DespawnRadius)));
	TArray<FDANpcId> Gone;
	for (const TPair<FDANpcId, TWeakObjectPtr<ADASimulationNpc>>& Pair : ActiveProxies)
	{
		const ADASimulationNpc* Proxy = Pair.Value.Get();
		if (!Proxy || !Viewers.ContainsByPredicate([Proxy, KeepSquared](const FVector& Viewer)
			{ return FVector::DistSquared(Viewer, Proxy->GetActorLocation()) <= KeepSquared; }))
		{
			Gone.Add(Pair.Key);
		}
	}
	for (const FDANpcId NpcId : Gone)
	{
		DespawnProxy(NpcId);
	}

	// One list for every viewer: GatherAliveNpcsNear empties it first, so it keeps its memory instead of allocating per player.
	TArray<FDANpcId> Near;
	for (const FVector& Viewer : Viewers)
	{
		Sim->GetSimulation().GatherAliveNpcsNear(Viewer, RelevanceRadius, Near);
		for (const FDANpcId NpcId : Near)
		{
			if (ActiveProxies.Num() >= MaxProxies)
			{
				return;
			}
			ForceSpawnProxy(NpcId);
		}
	}
}

ADASimulationNpc* UDASimulationNpcProxySubsystem::ForceSpawnProxy(FDANpcId NpcId)
{
	if (ADASimulationNpc* Existing = GetProxyActor(NpcId))
	{
		return Existing;
	}
	if (HeldBodies.Contains(NpcId))
	{
		return nullptr;
	}
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcRecord* Record = Sim && Sim->IsSimulationRunning() && LoadedClass ? Sim->GetSimulation().FindNpc(NpcId) : nullptr;
	if (!Record || !Record->IsAlive())
	{
		return nullptr;
	}
	const FTransform Where = FindSpawnTransform(Record->HomeLocation);
	ADASimulationNpc* Proxy = GetWorld()->SpawnActorDeferred<ADASimulationNpc>(LoadedClass, Where, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Proxy)
	{
		return nullptr;
	}
	Proxy->InitFromRecord(*Record, Sim->FindArchetype(Record->ArchetypeId), Sim->GetNpcTitle(NpcId));
	Proxy->FinishSpawning(Where);
	ActiveProxies.Add(NpcId, Proxy);
	OnNpcProxySpawned.Broadcast(NpcId);
	return Proxy;
}

void UDASimulationNpcProxySubsystem::HoldBody(FDANpcId NpcId)
{
	HeldBodies.Add(NpcId);
	DespawnProxy(NpcId);
}

void UDASimulationNpcProxySubsystem::DespawnProxy(FDANpcId NpcId)
{
	TWeakObjectPtr<ADASimulationNpc> Proxy;
	if (!ActiveProxies.RemoveAndCopyValue(NpcId, Proxy))
	{
		return;
	}
	if (Proxy.IsValid())
	{
		Proxy->Destroy();
	}
	OnNpcProxyDespawned.Broadcast(NpcId);
}

FVector UDASimulationNpcProxySubsystem::FindGroundPoint(const FVector& Point) const
{
	// Homes and errand points are planned flat around a centre, so on hills they sit in or above the ground, and some
	// land inside a building. Take the ground, and if something stands over it, the nearest open spot around it.
	const UDASimulationSettings* Settings = GetDefault<UDASimulationSettings>();
	const auto Trace = [this, Settings](const FVector& At, FVector& OutGround, bool& bOutCovered)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DANpcBodyGround), false);
		const FVector Starts[] = {At + FVector(0.0, 0.0, Settings->GroundTraceUp),
			At + FVector(0.0, 0.0, Settings->GroundTraceDown)}; // the second reaches down a hillside
		const FVector Ends[] = {At - FVector(0.0, 0.0, Settings->GroundTraceDown), At};
		bOutCovered = false;
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			FHitResult Hit;
			for (int32 Skips = 0; Skips < 8 && GetWorld()->LineTraceSingleByChannel(Hit, Starts[Pass], Ends[Pass], ECC_WorldStatic, Params); ++Skips)
			{
				const AActor* Actor = Hit.GetActor();
				if (!Actor || !Actor->ActorHasTag(TEXT("DA.Scenery")))
				{
					OutGround = Hit.ImpactPoint;
					return true;
				}
				bOutCovered = true;
				Params.AddIgnoredActor(Actor);
			}
		}
		return false;
	};

	FVector Ground = Point;
	bool bCovered = false;
	const bool bFound = Trace(Point, Ground, bCovered);
	if (!bCovered)
	{
		return bFound ? Ground : Point;
	}
	for (int32 Ring = 1; Ring <= 4; ++Ring)
	{
		for (int32 Step = 0; Step < 8; ++Step)
		{
			const double Angle = Step * UE_PI / 4.0;
			const FVector Near = Point + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * (350.0 * Ring);
			FVector Open;
			bool bNearCovered = false;
			if (Trace(Near, Open, bNearCovered) && !bNearCovered)
			{
				return Open;
			}
		}
	}
	return bFound ? Ground : Point;
}

FTransform UDASimulationNpcProxySubsystem::FindSpawnTransform(const FVector& Home) const
{
	const ADASimulationNpc* Defaults = LoadedClass ? LoadedClass->GetDefaultObject<ADASimulationNpc>() : nullptr;
	const float HalfHeight = Defaults ? Defaults->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.f;
	// Face a scattered direction so a crowd doesn't all stare one way; stable per home.
	const float Yaw = static_cast<float>(GetTypeHash(Home) % 360u);
	return FTransform(FRotator(0.f, Yaw, 0.f), FindGroundPoint(Home) + FVector(0.0, 0.0, HalfHeight + 2.0));
}

void UDASimulationNpcProxySubsystem::SetRegionPlaces(FName Region, const FDANpcRegionPlaces& Places)
{
	if (!Region.IsNone())
	{
		RegionPlaces.Add(Region, Places);
	}
}

void UDASimulationNpcProxySubsystem::CallGathering(FName Region, const FDANpcGathering& Gathering)
{
	if (!Region.IsNone())
	{
		Gatherings.Add(Region, Gathering);
	}
}

const FDANpcGathering* UDASimulationNpcProxySubsystem::FindGathering(FName Region) const
{
	const FDANpcGathering* Found = Gatherings.Find(Region);
	return Found && GetWorld()->GetTimeSeconds() < Found->UntilSeconds ? Found : nullptr;
}

FDANpcRegionPlaces UDASimulationNpcProxySubsystem::GetRegionPlaces(FName Region, const FVector& Home) const
{
	if (const FDANpcRegionPlaces* Found = RegionPlaces.Find(Region))
	{
		return *Found;
	}
	return FDANpcRegionPlaces::AroundHome(Home, GetDefault<UDASimulationSettings>()->HomelessWanderRadius);
}

ADASimulationNpc* UDASimulationNpcProxySubsystem::GetProxyActor(FDANpcId NpcId) const
{
	const TWeakObjectPtr<ADASimulationNpc>* Found = ActiveProxies.Find(NpcId);
	return Found ? Found->Get() : nullptr;
}

TArray<ADASimulationNpc*> UDASimulationNpcProxySubsystem::GetActiveProxies() const
{
	TArray<ADASimulationNpc*> Result;
	for (const TPair<FDANpcId, TWeakObjectPtr<ADASimulationNpc>>& Pair : ActiveProxies)
	{
		if (ADASimulationNpc* Proxy = Pair.Value.Get())
		{
			Result.Add(Proxy);
		}
	}
	return Result;
}
