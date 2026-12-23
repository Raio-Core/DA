// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DASpawnTable.generated.h"

/**
 * The spawn tables built into the code (DAEnemyPresets), so a spawn region can be filled from a dropdown before any
 * spawn table asset exists. A SpawnTable asset set on the region always wins. New values go at the end so placed
 * regions keep their choice.
 */
UENUM(BlueprintType)
enum class EDAStarterSpawnTable : uint8
{
	/** Wolves, bandits, skeletons and a brute. */
	Wilds,
	/** Deer herds, hares, boar, foxes, the odd bear and wolves. */
	HuntingGrounds,
	/** Wolf packs, a few deer, foxes and the odd bear. */
	Uplands,
	/** Blighted ground: Rootrot beasts, the root-touched and severed roots. */
	Rootrot,
	/** One power's outlaw camp. The region's StarterFaction names the power (Faction_EmberCrown, Faction_LastWard, ...). */
	OutlawCamp,
	/** One boss and the followers that fit it. The region's StarterBoss names the boss (Boss_GraftKnot, ...). */
	BossLair,
	/** Open grassland: a herd of wild horses, with hares and foxes about. */
	WildHerds,
};

/** One kind of enemy a region keeps alive. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDASpawnEntry
{
	GENERATED_BODY()

	/** A DAEnemy asset (enemy or boss definition). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (AllowedTypes = "DAEnemy"))
	FPrimaryAssetId Enemy;

	/** The region keeps between Min and Max of these alive; the count is rolled once when the region fills up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0"))
	int32 MinCount = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0"))
	int32 MaxCount = 4;

	/** Seconds after a death before its replacement appears. Bosses want a long one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "1.0", Units = "s"))
	float RespawnSeconds = 120.f;

	FName GetEnemyId() const { return Enemy.PrimaryAssetName; }
};

/**
 * What lives in a region. A spawn region actor in the level points at one, so a region is populated from data and
 * not from hand-placed enemies.
 */
UCLASS(BlueprintType, Const)
class DAENCOUNTERS_API UDASpawnTable : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType AssetType;

	/** The primary asset type of enemy definitions, for validation. */
	static FPrimaryAssetType EnemyAssetTypeName() { return FPrimaryAssetType(TEXT("DAEnemy")); }

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn")
	TArray<FDASpawnEntry> Entries;

	/** Enemies of one entry are placed at least this far apart, in cm, when there is room. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0.0", Units = "cm"))
	float MinSpacing = 400.f;
};

/** One enemy a region should create: which entry it belongs to and where, relative to the region's centre. */
struct DAENCOUNTERS_API FDASpawnSlot
{
	int32 EntryIndex = INDEX_NONE;
	FName EnemyId;
	/** Flat offset from the region centre, in cm. The spawner finds the ground height. */
	FVector2D Offset = FVector2D::ZeroVector;
	float YawDegrees = 0.f;
};

/** Turns a spawn table into a concrete list of slots. Pure and seeded: the same seed gives the same layout. */
struct DAENCOUNTERS_API FDASpawnPlanner
{
	static void Plan(TConstArrayView<FDASpawnEntry> Entries, float Radius, float MinSpacing, uint64 Seed, TArray<FDASpawnSlot>& OutSlots);

	/** One position for a respawn, away from the others when it can be. Seeded the same way. */
	static FVector2D PickOffset(float Radius, float MinSpacing, TConstArrayView<FVector2D> Existing, uint64 Seed);
};
