// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "DANpcSimulationSubsystem.h"
#include "DASimulation.h"
#include "DASimulationSettings.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "SimulationNpc/DASimulationNpc.h"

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
	RegionPlaces.Reset();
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

	for (const FVector& Viewer : Viewers)
	{
		TArray<FDANpcId> Near;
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
	// Homes and errand points are planned flat around a centre, so on hills they sit in or above the ground.
	const UDASimulationSettings* Settings = GetDefault<UDASimulationSettings>();
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DANpcBodyGround), false);
	const FVector Start = Point + FVector(0.0, 0.0, Settings->GroundTraceUp);
	const FVector End = Point - FVector(0.0, 0.0, Settings->GroundTraceDown);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params))
	{
		return Hit.ImpactPoint;
	}
	// Nothing below: the ground rises higher than GroundTraceUp here (a hillside), so look again from much higher.
	if (GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0.0, 0.0, Settings->GroundTraceDown), Point, ECC_WorldStatic, Params))
	{
		return Hit.ImpactPoint;
	}
	return Point;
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
