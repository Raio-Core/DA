// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DANpcSimulation.h"
#include "DANpcTypes.h"
#include "DASimClock.h"
#include "DANpcSimulationSubsystem.generated.h"

class UDANpcArchetype;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDANpcEventSignature, const FDANpcEvent&, Event);

/**
 * Runs the living NPC world on the server. Owns the FDANpcSimulation, feeds it fixed steps from an
 * FDASimClock (default 4 sim seconds per real second), and loads every UDANpcArchetype at begin play.
 *
 * Server only: on a client world it exists but never ticks and every call is refused, so nothing a client
 * does can create, kill or change an NPC. Items move only through the shared FDAInventory rules.
 *
 * Actors: none are spawned. GetAliveNpcsNear and OnNpcEvent are the hooks a later proxy system will use to
 * spawn stand-in actors around players and keep them in step with the records.
 */
UCLASS()
class DASIMULATION_API UDANpcSimulationSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The subsystem for WorldContextObject's world, or null. */
	static UDANpcSimulationSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem / UWorldSubsystem
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;

	/** True on the server once begin play has run and the simulation is enabled. */
	UFUNCTION(BlueprintPure, Category = "DA|Simulation")
	bool IsSimulationRunning() const { return bRunning; }

	/** Creates an NPC. Server only; returns an invalid ID on clients or for an unknown archetype. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation")
	FDANpcId AddNpc(const FDANpcSpawnParams& Params);

	/** Kills an NPC for good. Server only. False if unknown, already dead, or called on a client. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation")
	bool KillNpc(FDANpcId Id, EDANpcDeathCause Cause = EDANpcDeathCause::Killed);

	/** Copies an NPC's record. Server only. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation")
	bool GetNpc(FDANpcId Id, FDANpcRecord& OutRecord) const;

	/** Living NPCs whose home is within Radius of Origin. Server only. */
	UFUNCTION(BlueprintCallable, Category = "DA|Simulation")
	TArray<FDANpcId> GetAliveNpcsNear(FVector Origin, float Radius) const;

	UFUNCTION(BlueprintPure, Category = "DA|Simulation")
	double GetSimTimeSeconds() const { return Simulation.GetSimTimeSeconds(); }

	UFUNCTION(BlueprintPure, Category = "DA|Simulation")
	int32 NumNpcs() const { return Simulation.NumNpcs(); }

	UFUNCTION(BlueprintPure, Category = "DA|Simulation")
	int32 NumAliveNpcs() const { return Simulation.NumAlive(); }

	/** Everything that happened in the last steps (ate, crafted, died...). Server only; fires after each frame's steps. */
	UPROPERTY(BlueprintAssignable, Category = "DA|Simulation")
	FDANpcEventSignature OnNpcEvent;

	const UDANpcArchetype* FindArchetype(FName ArchetypeId) const;

	/** Native read access for server systems (save, proxies, debug). */
	const FDANpcSimulation& GetSimulation() const { return Simulation; }

	/** Server-only access to a living NPC's inventory, for trades and rewards through the shared rules. */
	FDAInventory* GetMutableNpcInventory(FDANpcId Id);

	const FDASimClock& GetClock() const { return Clock; }

private:
	void LoadArchetypes();

	FDANpcSimulation Simulation;
	FDASimClock Clock;
	bool bRunning = false;

	/** Events from the current frame's steps, broadcast and cleared at the end of Tick. */
	TArray<FDANpcEvent> PendingEvents;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UDANpcArchetype>> Archetypes;
};
