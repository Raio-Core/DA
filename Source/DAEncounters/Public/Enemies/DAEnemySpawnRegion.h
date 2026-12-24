// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Enemies/DASpawnTable.h"
#include "GameFramework/Actor.h"
#include "DAEnemySpawnRegion.generated.h"

class ADAEnemyCharacter;
class UDASpawnTable;

/** The built-in table a region uses when it has no SpawnTable asset. */
class UDAEnemyDefinition;

/**
 * Place one of these in a level to populate that patch of the world from data. On the server it reads its spawn table,
 * lays out the enemies inside its radius, and replaces each one a while after it dies. The enemies exist only while a
 * player is near (UDASpawnRegionSubsystem; Project Settings > DarkAge Performance > Enemy Regions).
 * Nothing is hand-placed: change the table and the region changes.
 *
 * Server only. Clients just see the replicated enemies.
 */
UCLASS(Blueprintable)
class DAENCOUNTERS_API ADAEnemySpawnRegion : public AActor
{
	GENERATED_BODY()

public:
	ADAEnemySpawnRegion();

	/** The region's name. Quests and rumours key off it, so use the same name as the NPC home regions of the nearby town. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	FName RegionName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	TSoftObjectPtr<UDASpawnTable> SpawnTable;

	/** With no SpawnTable set, fill the region from the built-in StarterTable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	bool bUseStarterTableWhenEmpty = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (EditCondition = "bUseStarterTableWhenEmpty"))
	EDAStarterSpawnTable StarterTable = EDAStarterSpawnTable::Wilds;

	/** For StarterTable OutlawCamp: the power the outlaws came from, e.g. Faction_EmberCrown or Faction_LastWard. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (EditCondition = "bUseStarterTableWhenEmpty && StarterTable == EDAStarterSpawnTable::OutlawCamp"))
	FName StarterFaction;

	/** For StarterTable BossLair: the boss, e.g. Boss_GraftKnot, Boss_SealEater, Boss_PyreWarden, Boss_HillReturned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (EditCondition = "bUseStarterTableWhenEmpty && StarterTable == EDAStarterSpawnTable::BossLair"))
	FName StarterBoss;

	/** Enemies appear anywhere inside this radius of the region's centre, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "100.0", Units = "cm"))
	float Radius = 3000.f;

	/** Changes the layout of the region without changing the table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	int32 LayoutSeed = 0;

	/** Keep this region's enemies in the world whether or not a player is near. It does not count towards Max Spawned Regions. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|On Approach")
	bool bAlwaysSpawned = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|On Approach", meta = (InlineEditConditionToggle))
	bool bOverrideSpawnDistance = false;

	/** Fill this region when a player is this near its edge. Unticked = the one in DarkAge Performance > Enemy Regions. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|On Approach", meta = (EditCondition = "bOverrideSpawnDistance", ClampMin = "1000.0", Units = "cm"))
	float SpawnDistance = 25000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|On Approach", meta = (InlineEditConditionToggle))
	bool bOverrideDespawnDelay = false;

	/** Empty this region this long after the last player left. Unticked = the one in DarkAge Performance > Enemy Regions. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|On Approach", meta = (EditCondition = "bOverrideDespawnDelay", ClampMin = "1.0", Units = "s"))
	float DespawnDelaySeconds = 30.f;

	/** Enemies alive from this region right now; none while no player is near. Server only. */
	UFUNCTION(BlueprintPure, Category = "Spawn")
	int32 GetNumAlive() const;

	/** The enemy IDs this region fields, in table order. Known whether or not a player is near (server, after BeginPlay). */
	UFUNCTION(BlueprintPure, Category = "Spawn")
	TArray<FName> GetEnemyIds() const;

	// ---- For UDASpawnRegionSubsystem, which decides when (server) ----

	/** Whether an enemy is missing that is not waiting out its respawn time. */
	bool HasVacancy() const;

	/** Creates one missing enemy. */
	void SpawnNextVacant();

	/** Removes the living enemies. Corpses stay for their own time, and respawn times keep running. */
	void DespawnEnemies();

	/** Whether a living enemy of this region is within Distance of any of these places. */
	bool HasEnemyNear(TConstArrayView<FVector> Places, double Distance) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FSlotState
	{
		FDASpawnSlot Slot;
		TWeakObjectPtr<ADAEnemyCharacter> Enemy;
		FTimerHandle RespawnTimer;
		int32 Spawns = 0;
		/** Nothing here and nothing coming: to be filled while the region is spawned. */
		bool bVacant = true;
	};

	void PopulateRegion();
	void SpawnSlot(int32 SlotIndex);
	void HandleRespawnDue(int32 SlotIndex);
	void HandleEnemyDied(ADAEnemyCharacter* Enemy);
	bool FindGround(const FVector2D& Offset, FVector& OutLocation) const;
	uint64 MakeSeed(int32 SlotIndex, int32 Spawns) const;

	/** Keeps the loaded definitions alive: spawned enemies point at them. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDAEnemyDefinition>> LoadedDefinitions;

	UPROPERTY(Transient)
	TObjectPtr<UDASpawnTable> Table;

	TArray<FSlotState> Slots;
};
