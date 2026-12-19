// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loop/DAStarterKit.h"
#include "Items/DAInventory.h"

EDAInventoryResult FDAStarterKit::Grant(const FDAItemCatalog& Catalog, TConstArrayView<FDAItemAmount> Items, int64 Coins,
	FDAInventory& Bag, int64& PlayerCoins, int64 PlayerCoinRoom)
{
	TArray<FDAItemAmount> Known;
	for (const FDAItemAmount& Item : Items)
	{
		if (Item.Count > 0 && Catalog.FindItemDefinition(Item.GetItemId()))
		{
			Known.Add(Item);
		}
	}
	if (!Known.IsEmpty())
	{
		const EDAInventoryResult Result = Bag.Exchange(Catalog, TArray<FDAItemAmount>(), Known);
		if (Result != EDAInventoryResult::Success)
		{
			return Result;
		}
	}
	PlayerCoins += FMath::Clamp<int64>(Coins, 0, FMath::Max<int64>(0, PlayerCoinRoom));
	return EDAInventoryResult::Success;
}
