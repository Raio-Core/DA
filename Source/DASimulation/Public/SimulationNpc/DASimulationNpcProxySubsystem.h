// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "SimulationNpc/DANpcBodyErrands.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/SoftObjectPtr.h"
#include "DASimulationNpcProxySubsystem.generated.h"

class ADASimulationNpc;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDANpcProxyEventSignature, FDANpcId, NpcId);

/**
 * Server only. Keeps a stand-in actor (ADASimulationNpc) at the home of each living NPC near a player, and removes it
 * when everyone has left. The NPC lives on in the simulation either way.
 *
 * On by default (Project Settings > DarkAge Simulation > NPC Bodies > bNpcBodiesEnabled), spawning the C++
 * ADASimulationNpc with the project's default body looks. To use a Blueprint body instead, set in DefaultGame.ini:
 *   [/Script/DASimulation.DASimulationNpcProxySubsystem]
 *   SimulationNpcClass=/Game/DarkAge/Characters/NPC/BP_SimulationNpc.BP_SimulationNpc_C
 */
UCLASS(Config = Game)
class DASIMULATION_API UDASimulationNpcProxySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDASimulationNpcProxySubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;

	/** An NPC whose home is this close to a player gets a body. */
	UPROPERTY(Config)
	float RelevanceRadius = 5000.f;

	/** A body this far from every player is removed. Kept above RelevanceRadius so bodies don't flicker at the edge. */
	UPROPERTY(Config)
	float DespawnRadius = 6000.f;

	UPROPERTY(Config)
	int32 MaxProxies = 50;

	/** Seconds between checks. */
	UPROPERTY(Config)
	float RelevanceCheckInterval = 2.f;

	/** The actor to spawn. Empty = ADASimulationNpc itself. */
	UPROPERTY(Config)
	TSoftClassPtr<ADASimulationNpc> SimulationNpcClass;

	UPROPERTY(BlueprintAssignable, Category = "NPC Proxy")
	FDANpcProxyEventSignature OnNpcProxySpawned;

	UPROPERTY(BlueprintAssignable, Category = "NPC Proxy")
	FDANpcProxyEventSignature OnNpcProxyDespawned;

	/** The NPC's body, or null if it has none now. */
	UFUNCTION(BlueprintCallable, Category = "NPC Proxy")
	ADASimulationNpc* GetProxyActor(FDANpcId NpcId) const;

	/** Spawns a body now whatever the distance (debug). The next check removes it again if nobody is near. */
	UFUNCTION(BlueprintCallable, Category = "NPC Proxy")
	ADASimulationNpc* ForceSpawnProxy(FDANpcId NpcId);

	UFUNCTION(BlueprintCallable, Category = "NPC Proxy")
	void DespawnProxy(FDANpcId NpcId);

	/**
	 * Something else is this NPC's body for now (a guard with weapon drawn): removes the stand-in and keeps it away until
	 * ReleaseBody. Each hold needs its release.
	 */
	void HoldBody(FDANpcId NpcId);
	void ReleaseBody(FDANpcId NpcId) { HeldBodies.Remove(NpcId); }

	UFUNCTION(BlueprintCallable, Category = "NPC Proxy")
	TArray<ADASimulationNpc*> GetActiveProxies() const;

	/** Where bodies of Region work, trade and stroll. Settlements call this at begin play; the last call wins. */
	UFUNCTION(BlueprintCallable, Category = "NPC Proxy")
	void SetRegionPlaces(FName Region, const FDANpcRegionPlaces& Places);

	/** Region's places, or places around Home (WanderRadius from Project Settings) if none were set. */
	FDANpcRegionPlaces GetRegionPlaces(FName Region, const FVector& Home) const;

	/** Server: calls Region's people together. Replaces an earlier call. Only bodies move; the simulation is not touched. */
	UFUNCTION(BlueprintCallable, Category = "NPC Proxy")
	void CallGathering(FName Region, const FDANpcGathering& Gathering);

	/** The call now going out to Region's people, or null when there is none or it is over. */
	const FDANpcGathering* FindGathering(FName Region) const;

	/** The ground under or near Point (two traces, see NPC Bodies settings), or Point itself if there is none. */
	FVector FindGroundPoint(const FVector& Point) const;

private:
	void UpdateRelevance();

	/** Where a body for an NPC living at Home stands: on the ground below or above Home, else at Home. */
	FTransform FindSpawnTransform(const FVector& Home) const;

	TMap<FDANpcId, TWeakObjectPtr<ADASimulationNpc>> ActiveProxies;

	/** NPCs shown by some other actor right now; they get no stand-in. */
	TSet<FDANpcId> HeldBodies;

	TMap<FName, FDANpcRegionPlaces> RegionPlaces;
	TMap<FName, FDANpcGathering> Gatherings;

	UPROPERTY(Transient)
	TSubclassOf<ADASimulationNpc> LoadedClass;

	float SecondsSinceCheck = 0.f;
};
