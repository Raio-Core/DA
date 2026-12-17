// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUICharacterLogic.h"

namespace DAUICharacterLogic
{
	int32 FindEmptyBagSlot(TConstArrayView<FDAInventorySlot> Slots)
	{
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			if (Slots[i].IsEmpty())
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	int32 SplitCount(int32 Count)
	{
		return Count >= 2 ? Count / 2 : 0;
	}

	int32 FindEquipSlot(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, const FDAEquipment& Equipment, FName ItemId)
	{
		int32 FirstOccupied = INDEX_NONE;
		for (int32 i = 0; i < Layout.NumSlots(); ++i)
		{
			if (Layout.IsTetherSlot(i) || FDAEquipment::CanItemGoInSlot(Catalog, Layout, ItemId, i) != EDAEquipmentResult::Success)
			{
				continue;
			}
			if (Equipment.IsSlotEmpty(i))
			{
				return i;
			}
			if (FirstOccupied == INDEX_NONE)
			{
				FirstOccupied = i;
			}
		}
		if (FirstOccupied != INDEX_NONE)
		{
			return FirstOccupied;
		}
		return FindTetherSlot(Catalog, Layout, Equipment, ItemId);
	}

	int32 FindTetherSlot(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, const FDAEquipment& Equipment, FName ItemId)
	{
		for (int32 i = 0; i < Layout.NumSlots(); ++i)
		{
			if (Layout.IsTetherSlot(i) && Equipment.IsSlotEmpty(i)
				&& FDAEquipment::CanItemGoInSlot(Catalog, Layout, ItemId, i) == EDAEquipmentResult::Success)
			{
				return i;
			}
		}
		return INDEX_NONE;
	}
}
