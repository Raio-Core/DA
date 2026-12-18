// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Enemies/DASpawnTable.h"
#include "GameFramework/Actor.h"
#include "DAEnemySpawnRegion.generated.h"

class ADAEnemyCharacter;
class UDASpawnTable;

/** The built-in table a region uses when it has no SpawnTable asset. */
UENUM(BlueprintType)
enum class EDAStarterSpawnTable : uint8
{
	/** Wolves, bandits, skeletons and a brute. */
	Wilds,
	/** Deer herds, hares, boar, foxes, the odd bear and wolves. */
	HuntingGrounds,
	/** Wolf packs, a few deer, foxes and the odd bear. */
	Uplands,
};
class UDAEnemyDefinition;

/**
 * Place one of these in a level to populate that patch of the world from data. On the server it reads its spawn table,
 * lays out the enemies inside its radius, spawns them, and replaces each one a while after it dies.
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

	/** Enemies appear anywhere inside this radius of the region's centre, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "100.0", Units = "cm"))
	float Radius = 3000.f;

	/** Changes the layout of the region without changing the table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	int32 LayoutSeed = 0;

	/** Enemies alive from this region right now. Server only. */
	UFUNCTION(BlueprintPure, Category = "Spawn")
	int32 GetNumAlive() const;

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
	};

	void PopulateRegion();
	void SpawnSlot(int32 SlotIndex);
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
