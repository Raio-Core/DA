// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAEnemyLoot.h"
#include "Loot/DADeathDrop.h"

FDALootRollResult FDALootRoll::Roll(const FDALootTable& Table, uint64 Seed)
{
	FDALootRollResult Result;
	FDADropRandom Random(Seed);

	for (const FDALootEntry& Entry : Table.Entries)
	{
		// Always draw, even for entries that cannot drop, so editing one entry's chance never changes the rolls after it.
		const uint32 ChanceRoll = Random.NextBelow(10000);
		const uint32 CountRoll = Random.NextBelow(0x7fffffff);

		const FName ItemId = Entry.Item.GetItemId();
		const int32 Min = FMath::Max(1, Entry.Item.Count);
		const int32 Max = FMath::Max(Min, Entry.MaxCount);
		if (ItemId.IsNone() || static_cast<int32>(ChanceRoll) >= Entry.ChanceBasisPoints)
		{
			continue;
		}
		const int32 Count = Min + static_cast<int32>(CountRoll % static_cast<uint32>(Max - Min + 1));
		Result.Items.Emplace(ItemId, Count);
	}

	const uint32 CoinRoll = Random.NextBelow(0x7fffffff);
	if (Table.MaxCoins > 0)
	{
		const int64 Min = FMath::Clamp(Table.MinCoins, 0, Table.MaxCoins);
		const int64 Max = Table.MaxCoins;
		Result.Coins = Min + static_cast<int64>(CoinRoll % static_cast<uint64>(Max - Min + 1));
	}
	return Result;
}
