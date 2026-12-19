// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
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

	UFUNCTION(BlueprintCallable, Category = "NPC Proxy")
	TArray<ADASimulationNpc*> GetActiveProxies() const;

private:
	void UpdateRelevance();

	/** Where a body for an NPC living at Home stands: on the ground below or above Home, else at Home. */
	FTransform FindSpawnTransform(const FVector& Home) const;

	TMap<FDANpcId, TWeakObjectPtr<ADASimulationNpc>> ActiveProxies;

	UPROPERTY(Transient)
	TSubclassOf<ADASimulationNpc> LoadedClass;

	float SecondsSinceCheck = 0.f;
};
