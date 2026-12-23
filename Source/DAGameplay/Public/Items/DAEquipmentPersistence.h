// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemProvenance.h"

class FDAItemCatalog;
struct FDAEquipment;
struct FDAEquipmentLayout;
struct FDAInventory;

/** One worn item as saved. */
struct FDASavedGear
{
	/** The layout slot it was worn in. The name finds the slot again; the index only tells apart slots that share a name. */
	FName SlotName;
	int32 SlotIndex = INDEX_NONE;

	FName ItemId;
	/** Durability the item has lost, as in FDAEquipment::Wear. */
	int32 Wear = 0;
	/** Its maker's mark, unset for unmarked gear. */
	FDAItemProvenance Provenance;

	bool operator==(const FDASavedGear& Other) const
	{
		return SlotName == Other.SlotName && SlotIndex == Other.SlotIndex && ItemId == Other.ItemId && Wear == Other.Wear
			&& Provenance == Other.Provenance;
	}
};

/**
 * The player section "DAEquipment" in the server checkpoint: what a player is wearing. It is written in the same record
 * as their bags, so an item moving between the two is never saved in both or in neither.
 *
 * Layout, version 2 (FDASaveWriter, little-endian):
 *   u32 count, then per worn item: name SlotName, u8 SlotIndex, name ItemId, i32 Wear, bool marked, and if so its
 *   maker's mark (DAItemProvenancePersistence).
 * Version 1 had no marks; Read still takes it. Anything else an item comes to carry goes at the end of each entry as
 * version 3.
 */
namespace DAEquipmentPersistence
{
	inline const FName PlayerSectionId = FName(TEXT("DAEquipment"));
	constexpr uint32 SectionVersion = 2;

	/** Whether a slot is saved: its switch if it has one, otherwise yes. */
	DAGAMEPLAY_API bool IsSlotSaved(const TMap<FName, bool>& SlotSwitches, FName SlotName);

	/** Every worn item in a slot that is saved. */
	DAGAMEPLAY_API TArray<FDASavedGear> Capture(const FDAEquipment& Equipment, const FDAEquipmentLayout& Layout, const TMap<FName, bool>& SlotSwitches);

	DAGAMEPLAY_API void Write(const TArray<FDASavedGear>& Gear, TArray<uint8>& OutData);

	/** False (with a reason, and OutGear untouched) for an unknown version, damaged bytes, bad values or a repeated slot. */
	DAGAMEPLAY_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDASavedGear>& OutGear, FString& OutError);

	/**
	 * Replaces what Equipment holds with Gear. Inventory must already hold the player's saved bags.
	 *
	 * Nothing saved is dropped if the layout or an item has changed since:
	 *  - An item goes back to the slot it was in, whether or not that slot's save switch is on now.
	 *  - An item whose definition is gone stays in its slot, by ID, as in the bags.
	 *  - An item whose slot is gone, or no longer takes it, goes to the bags, ignoring the weight limit.
	 *  - With the bags full it stays in its slot if there is one. If there is none, this fails and changes nothing.
	 */
	DAGAMEPLAY_API bool Restore(const TArray<FDASavedGear>& Gear, const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout,
		FDAEquipment& Equipment, FDAInventory& Inventory, FString& OutError);
}
