// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAEquipment.h"
#include "Items/DAInventory.h"
#include "Zones/DAZoneRiskTypes.h"

class FDAItemCatalog;

/**
 * Small seeded random number generator (SplitMix64). Written out here rather than using FRandomStream so the
 * sequence is the same on every platform, compiler and engine version: a death with the same seed always
 * drops the same items, which makes drops testable and lets support replay a disputed death from the log.
 */
class DAGAMEPLAY_API FDADropRandom
{
public:
	explicit FDADropRandom(uint64 Seed) : State(Seed) {}

	uint64 Next();

	/** Uniform-enough value in [0, Bound). Bound 0 gives 0. */
	uint32 NextBelow(uint32 Bound);

	/** Fisher-Yates shuffle, in place. */
	template<typename T>
	void Shuffle(TArray<T>& Values)
	{
		for (int32 Index = Values.Num() - 1; Index > 0; --Index)
		{
			const int32 Other = static_cast<int32>(NextBelow(static_cast<uint32>(Index + 1)));
			if (Other != Index)
			{
				Values.Swap(Index, Other);
			}
		}
	}

private:
	uint64 State;
};

/** One stack leaving a dead character: where it came from and what it is. */
struct DAGAMEPLAY_API FDADroppedStack
{
	FDADroppedStack() = default;
	FDADroppedStack(bool bInFromEquipment, int32 InSourceSlot, FName InItemId, int32 InCount, int32 InWear = 0, const FDAItemProvenance& InProvenance = FDAItemProvenance())
		: bFromEquipment(bInFromEquipment), SourceSlot(InSourceSlot), ItemId(InItemId), Count(InCount), Wear(InWear), Provenance(InProvenance)
	{
	}

	/** True for a worn item (SourceSlot is an equipment slot), false for a carried one (an inventory slot). */
	bool bFromEquipment = false;
	int32 SourceSlot = INDEX_NONE;
	FName ItemId;
	int32 Count = 0;
	/** Durability lost (FDAInventorySlot::Wear). */
	int32 Wear = 0;
	/** Maker's mark (FDAInventorySlot::Provenance). */
	FDAItemProvenance Provenance;

	bool operator==(const FDADroppedStack& Other) const
	{
		return bFromEquipment == Other.bFromEquipment && SourceSlot == Other.SourceSlot && ItemId == Other.ItemId && Count == Other.Count && Wear == Other.Wear
			&& Provenance == Other.Provenance;
	}
};

/** What a death drops, and what the character keeps. Nothing has been changed yet when this is returned. */
struct DAGAMEPLAY_API FDADeathDropResult
{
	/** Carried stacks by inventory slot order, then worn items by equipment slot order. */
	TArray<FDADroppedStack> Drops;

	/** The inventory with the drops taken out. */
	FDAInventory InventoryAfter;

	/** The equipment with the dropped gear taken off. Tether slots are always as they were. */
	FDAEquipment EquipmentAfter;

	bool HasDrops() const { return Drops.Num() > 0; }
	int32 NumItemsDropped() const;
	int32 NumInventoryItemsDropped() const;
	int32 NumEquipmentItemsDropped() const;
};

/**
 * Death-drop rules as pure functions over the actor-free inventory and equipment. The server runs this for
 * players on death; the NPC simulation can run it for NPCs with the same results.
 *
 * Which items drop:
 *  - Carried: every non-empty slot is eligible unless its item is unknown to the catalog or has an exempt tag.
 *    With N eligible items and a share of S basis points, exactly round(N * S / 10000) items drop (half rounds up).
 *    Each eligible stack first gives up floor(Count * S / 10000); the items still owed are taken one each from
 *    stacks that had a remainder, in seeded random order. So big stacks always lose their share and which
 *    single items (swords, rings) go is down to the seed.
 *  - Worn: every occupied slot that is not a Tether slot is eligible unless its item is unknown or exempt.
 *    With M eligible slots, exactly round(M * S / 10000) of them drop, picked in seeded random order.
 *  - Tether slots never drop. Equipment that does not match the layout is left alone entirely.
 *
 * The same inputs and seed always give the same result.
 */
struct DAGAMEPLAY_API FDADeathDrop
{
	static FDADeathDropResult Compute(const FDAItemCatalog& Catalog, EDAZoneRiskTier Tier, const FDADeathDropRules& Rules,
		const FDAInventory& Inventory, const FDAEquipmentLayout& Layout, const FDAEquipment& Equipment, uint64 Seed);

	/** Whether ItemId can drop at all under Rules: known to the catalog and not carrying an exempt tag. */
	static bool IsItemEligible(const FDAItemCatalog& Catalog, const FDADeathDropRules& Rules, FName ItemId);

	/** round(Count * BasisPoints / 10000), half up, without overflow. */
	static int64 ShareOf(int64 Count, int32 BasisPoints);
};
