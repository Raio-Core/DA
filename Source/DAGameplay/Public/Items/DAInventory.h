// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemProvenance.h"
#include "Items/DAItemTypes.h"
#include "Misc/Optional.h"
#include "DAInventory.generated.h"

/** One inventory slot: an item ID, how many, how worn they are, and the maker's mark of a crafted item. Empty when Count is 0. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAInventorySlot
{
	GENERATED_BODY()

	FDAInventorySlot() = default;
	FDAInventorySlot(FName InItemId, int32 InCount, int32 InWear = 0) : ItemId(InItemId), Count(InCount), Wear(InWear) {}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	FName ItemId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	int32 Count = 0;

	/**
	 * Durability these items have lost: 0 = as new. It belongs to the item, so it goes wherever the item goes (worn, bank,
	 * remains, saves). Only equally worn items share a slot. What is left is FDADurabilityRules::Remaining.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	int32 Wear = 0;

	/** Set only on a slot holding exactly one crafted item that never stacks. Server-written; goes wherever the item goes. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	FDAItemProvenance Provenance;

	bool IsEmpty() const { return Count <= 0 || ItemId.IsNone(); }
	bool HasProvenance() const { return Provenance.IsSet(); }
	void Clear() { *this = FDAInventorySlot(); }

	/** True if one more ItemId, worn by InWear and without a mark, may share this slot. A marked item is one particular item. */
	bool StacksWith(FName InItemId, int32 InWear) const { return !IsEmpty() && ItemId == InItemId && Wear == InWear && !HasProvenance(); }

	bool operator==(const FDAInventorySlot& Other) const
	{
		return ItemId == Other.ItemId && Count == Other.Count && Wear == Other.Wear && Provenance == Other.Provenance;
	}
	bool operator!=(const FDAInventorySlot& Other) const { return !(*this == Other); }
};

/**
 * An inventory as plain data: fixed slots of (item ID, count) and an optional weight limit.
 *
 * No actor, component or world is needed, so the server-side NPC simulation can hold thousands of
 * these and run the same rules players do. UDAInventoryComponent wraps one for players and replicates it.
 *
 * Every mutating call either fully succeeds or returns a failure and leaves the inventory exactly as
 * it was. These calls are the server's rules: only server code should call the mutating ones.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAInventory
{
	GENERATED_BODY()

	/** Hard caps that reject absurd input before any work is done. */
	static constexpr int32 MaxSlotCount = 512;
	static constexpr int32 MaxRequestCount = 1000000;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	TArray<FDAInventorySlot> Slots;

	/** Weight limit. 0 means no limit. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	float MaxWeight = 0.f;

	/** Clears the inventory and gives it NumSlots empty slots (clamped to 0..MaxSlotCount). */
	void Initialize(int32 NumSlots, float InMaxWeight = 0.f);

	int32 NumSlots() const { return Slots.Num(); }
	bool IsValidSlot(int32 SlotIndex) const { return Slots.IsValidIndex(SlotIndex); }

	/** Total of ItemId across all slots. */
	int32 CountItem(FName ItemId) const { return CountMatching(ItemId, TOptional<int32>{}); }

	/** Total of ItemId that is as new. For anything that keeps goods by ID, which would forget the wear. */
	int32 CountUnwornItem(FName ItemId) const { return CountMatching(ItemId, TOptional<int32>(0)); }

	/**
	 * Total of ItemId worn by exactly Wear (0 = as new) that carries no maker's mark. For trade that keeps the wear and
	 * shows it. Marked copies are traded one by one, see FindMarkedCopy.
	 */
	int32 CountWornItem(FName ItemId, int32 Wear) const { return CountMatching(ItemId, Wear); }

	/** Total of ItemId that is as new and carries no maker's mark. Marked copies are traded one by one, see FindMarkedCopy. */
	int32 CountPlainItem(FName ItemId) const { return CountMatching(ItemId, EFilter::Plain); }

	/** The slot of the marked item whose mark has this InstanceId, or INDEX_NONE. An invalid ID matches nothing. */
	int32 FindMarkedCopy(FName ItemId, const FGuid& InstanceId) const;

	/** Sum of item weights. Items the catalog no longer knows weigh nothing. */
	float GetTotalWeight(const FDAItemCatalog& Catalog) const;

	/** True if every item in Amounts is held in at least that quantity. */
	bool HasItems(TConstArrayView<FDAItemAmount> Amounts) const;

	// ---- Queries (same checks as the matching mutation, no change) ----

	EDAInventoryResult CanAddItem(const FDAItemCatalog& Catalog, FName ItemId, int32 Count, int32 Wear = 0) const;
	EDAInventoryResult CanExchange(const FDAItemCatalog& Catalog, TConstArrayView<FDAItemAmount> ToRemove, TConstArrayView<FDAItemAmount> ToAdd) const;
	EDAInventoryResult CanCraft(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe) const;

	// ---- Mutations (server only) ----

	/** Adds Count of ItemId, each worn by Wear: tops up equally worn stacks first, then fills empty slots. All or nothing. */
	EDAInventoryResult AddItem(const FDAItemCatalog& Catalog, FName ItemId, int32 Count, int32 Wear = 0);

	/**
	 * Removes Count of ItemId from wherever it is held, last slots first, worn or not. All or nothing.
	 * Unmarked copies go first, then marked ones from crude to masterwork, so spending "a sword" (a recipe input, a sale)
	 * never takes the masterwork while a lesser one is there.
	 */
	EDAInventoryResult RemoveItem(FName ItemId, int32 Count) { return RemoveMatching(ItemId, Count, TOptional<int32>{}); }

	/**
	 * RemoveItem that only takes items that are as new. For anything that keeps the item by ID and count alone.
	 * The marks of any crafted copies taken are added to OutMarks, if given.
	 */
	EDAInventoryResult RemoveUnwornItem(FName ItemId, int32 Count, TArray<FDAItemProvenance>* OutMarks = nullptr) { return RemoveMatching(ItemId, Count, EFilter::Unworn, OutMarks); }

	/** RemoveItem that only takes items that are as new and carry no maker's mark. */
	EDAInventoryResult RemovePlainItem(FName ItemId, int32 Count) { return RemoveMatching(ItemId, Count, EFilter::Plain); }

	/** RemoveItem that only takes unmarked items worn by exactly Wear. The caller must keep Wear with them. */
	EDAInventoryResult RemoveWornItem(FName ItemId, int32 Count, int32 Wear) { return RemoveMatching(ItemId, Count, Wear); }

	/** Moves Count of ItemId from one inventory to another, last slots first, each keeping its wear and maker's mark. All or nothing across both. */
	static EDAInventoryResult Transfer(const FDAItemCatalog& Catalog, FDAInventory& From, FDAInventory& To, FName ItemId, int32 Count);

	/** Removes Count items from one slot. */
	EDAInventoryResult RemoveFromSlot(int32 SlotIndex, int32 Count);

	/**
	 * Moves Count items from one slot to another.
	 *  - Empty target: moves them (a partial count splits the stack).
	 *  - Same item in target, equally worn: merges, if all of Count fits under the stack size.
	 *  - Different item (or wear, or a marked item) in target: swaps the two slots, only when moving the whole source stack.
	 */
	EDAInventoryResult MoveItem(const FDAItemCatalog& Catalog, int32 FromSlot, int32 ToSlot, int32 Count);

	/** Removes ToRemove, then adds ToAdd, as one step. The base of crafting, trades and NPC production. */
	EDAInventoryResult Exchange(const FDAItemCatalog& Catalog, TConstArrayView<FDAItemAmount> ToRemove, TConstArrayView<FDAItemAmount> ToAdd);

	/** Consumes the recipe's inputs and produces its outputs. Timing is the caller's job. */
	EDAInventoryResult Craft(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe);

	// ---- Maker's marks (server only) ----

	/**
	 * Craft, then puts Stamp on every output that cannot stack (one copy per slot, each with its own InstanceId,
	 * see FDAItemProvenanceRules::ForCopy). Stackable outputs are added as usual. With an unset Stamp this is Craft.
	 */
	EDAInventoryResult CraftWithProvenance(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe, const FDAItemProvenance& Stamp);

	/**
	 * Adds one slot's worth of items as they are, with their wear and mark. A marked item goes into the first empty slot;
	 * anything else is AddItem. A mark on an item that can stack, or on a count other than 1, is dropped rather than
	 * copied onto several items. All or nothing; same space and weight rules.
	 */
	EDAInventoryResult AddStack(const FDAItemCatalog& Catalog, const FDAInventorySlot& Stack);

	/** Adds Event to the mark of the item in SlotIndex. False (and no change) if the slot holds no marked item. */
	bool RecordProvenanceEvent(int32 SlotIndex, const FDAProvenanceEvent& Event);

private:
	/** Wear unset = any copy, marked or not. Set = unmarked copies worn by exactly that. */
	int32 CountMatching(FName ItemId, TOptional<int32> Wear) const;
	EDAInventoryResult RemoveMatching(FName ItemId, int32 Count, TOptional<int32> Wear);

	/** Which copies of an item count. */
	enum class EFilter : uint8
	{
		Any,
		/** As new. */
		Unworn,
		/** As new and unmarked. */
		Plain,
	};

	static bool Matches(const FDAInventorySlot& Slot, FName ItemId, EFilter Filter);
	int32 CountMatching(FName ItemId, EFilter Filter) const;
	EDAInventoryResult RemoveMatching(FName ItemId, int32 Count, EFilter Filter, TArray<FDAItemProvenance>* OutMarks = nullptr);

	static bool IsValidRequestCount(int32 Count) { return Count > 0 && Count <= MaxRequestCount; }
};
