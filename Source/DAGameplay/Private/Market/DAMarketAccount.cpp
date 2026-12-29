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

EDAInventoryResult FDAInventoryMarketAccount::AddMarkedItem(FName ItemId, const FDAItemProvenance& Mark)
{
	FDAInventorySlot Item(ItemId, 1);
	Item.Provenance = Mark;
	return Inventory.AddStack(Catalog, Item);
}

EDAInventoryResult FDAInventoryMarketAccount::RemoveItem(FName ItemId, int32 Count, TArray<FDAItemProvenance>& OutMarks)
{
	return Inventory.RemoveUnwornItem(ItemId, Count, &OutMarks);
}

int32 FDAInventoryMarketAccount::CountWornItem(FName ItemId, int32 Wear) const
{
	return Inventory.CountWornItem(ItemId, Wear);
}

EDAInventoryResult FDAInventoryMarketAccount::CanAddWornItem(FName ItemId, int32 Count, int32 Wear) const
{
	return Inventory.CanAddItem(Catalog, ItemId, Count, Wear);
}

EDAInventoryResult FDAInventoryMarketAccount::AddWornItem(FName ItemId, int32 Count, int32 Wear)
{
	return Inventory.AddItem(Catalog, ItemId, Count, Wear);
}

EDAInventoryResult FDAInventoryMarketAccount::RemoveWornItem(FName ItemId, int32 Count, int32 Wear)
{
	return Inventory.RemoveWornItem(ItemId, Count, Wear);
}

bool FDAInventoryMarketAccount::FindCopy(FName ItemId, const FGuid& Copy, FDAInventorySlot& OutItem) const
{
	const int32 SlotIndex = Inventory.FindMarkedCopy(ItemId, Copy);
	if (SlotIndex == INDEX_NONE)
	{
		return false;
	}
	OutItem = Inventory.Slots[SlotIndex];
	return true;
}

EDAInventoryResult FDAInventoryMarketAccount::RemoveCopy(FName ItemId, const FGuid& Copy)
{
	const int32 SlotIndex = Inventory.FindMarkedCopy(ItemId, Copy);
	return SlotIndex != INDEX_NONE ? Inventory.RemoveFromSlot(SlotIndex, 1) : EDAInventoryResult::NotEnoughItems;
}

EDAInventoryResult FDAInventoryMarketAccount::AddCopy(const FDAInventorySlot& Item)
{
	return Inventory.AddStack(Catalog, Item);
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
