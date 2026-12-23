// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Market/DAMarketAccount.h"
#include "Economy/DACoinPurse.h"
#include "Items/DAInventory.h"

int32 FDAInventoryMarketAccount::CountItem(FName ItemId) const
{
	return Inventory.CountUnwornItem(ItemId);
}

EDAInventoryResult FDAInventoryMarketAccount::CanAddItem(FName ItemId, int32 Count) const
{
	return Inventory.CanAddItem(Catalog, ItemId, Count);
}

EDAInventoryResult FDAInventoryMarketAccount::AddItem(FName ItemId, int32 Count)
{
	return Inventory.AddItem(Catalog, ItemId, Count);
}

EDAInventoryResult FDAInventoryMarketAccount::RemoveItem(FName ItemId, int32 Count)
{
	return Inventory.RemoveUnwornItem(ItemId, Count);
}

int64 FDAInventoryMarketAccount::GetCoins() const
{
	return Purse.GetCoins();
}

int64 FDAInventoryMarketAccount::GetCoinRoom() const
{
	return Purse.GetRoom();
}

bool FDAInventoryMarketAccount::AddCoins(int64 Amount)
{
	return Purse.Add(Amount);
}

bool FDAInventoryMarketAccount::RemoveCoins(int64 Amount)
{
	return Purse.Remove(Amount);
}
