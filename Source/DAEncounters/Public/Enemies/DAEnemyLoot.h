// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemTypes.h"
#include "DAEnemyLoot.generated.h"

/** One possible drop. Each entry rolls on its own, so a table can drop several things or nothing. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDALootEntry
{
	GENERATED_BODY()

	/** The item and the smallest stack (Count). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	FDAItemAmount Item;

	/** Largest stack. Values below Item.Count are treated as Item.Count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "1"))
	int32 MaxCount = 1;

	/** Chance this entry drops, in basis points: 10000 always, 2500 one time in four. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0", ClampMax = "10000"))
	int32 ChanceBasisPoints = 10000;
};

/** What an enemy drops: independent item rolls plus coin. Pure data; FDALootRoll turns it into a result. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDALootTable
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	TArray<FDALootEntry> Entries;

	/** Coin dropped, uniform between Min and Max (smallest coin units, like the wallet). Max 0 = no coin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0"))
	int32 MinCoins = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0"))
	int32 MaxCoins = 0;
};

/** The result of one roll. */
struct DAENCOUNTERS_API FDALootRollResult
{
	/** One stack per dropped entry, in table order. */
	TArray<FDAItemAmount> Items;
	int64 Coins = 0;
};

/** Rolls a loot table with a seeded generator, so a kill with the same seed always drops the same things. */
struct DAENCOUNTERS_API FDALootRoll
{
	static FDALootRollResult Roll(const FDALootTable& Table, uint64 Seed);
};
