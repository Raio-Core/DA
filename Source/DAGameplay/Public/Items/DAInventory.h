// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemProvenance.h"
#include "Items/DAItemTypes.h"
#include "DAInventory.generated.h"

/** One inventory slot: an item ID, how many, and the maker's mark of a crafted non-stacking item. Empty when Count is 0. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAInventorySlot
{
	GENERATED_BODY()

	FDAInventorySlot() = default;
	FDAInventorySlot(FName InItemId, int32 InCount) : ItemId(InItemId), Count(InCount) {}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	FName ItemId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	int32 Count = 0;

	/** Set only on a slot holding exactly one crafted non-stacking item. Server-written; moves with the item. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	FDAItemProvenance Provenance;

	bool IsEmpty() const { return Count <= 0 || ItemId.IsNone(); }
	bool HasProvenance() const { return Provenance.IsSet(); }
	void Clear() { ItemId = NAME_None; Count = 0; Provenance.Reset(); }

	bool operator==(const FDAInventorySlot& Other) const { return ItemId == Other.ItemId && Count == Other.Count && Provenance == Other.Provenance; }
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
	int32 CountItem(FName ItemId) const;

	/** Sum of item weights. Items the catalog no longer knows weigh nothing. */
	float GetTotalWeight(const FDAItemCatalog& Catalog) const;

	/** True if every item in Amounts is held in at least that quantity. */
	bool HasItems(TConstArrayView<FDAItemAmount> Amounts) const;

	// ---- Queries (same checks as the matching mutation, no change) ----

	EDAInventoryResult CanAddItem(const FDAItemCatalog& Catalog, FName ItemId, int32 Count) const;
	EDAInventoryResult CanExchange(const FDAItemCatalog& Catalog, TConstArrayView<FDAItemAmount> ToRemove, TConstArrayView<FDAItemAmount> ToAdd) const;
	EDAInventoryResult CanCraft(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe) const;

	// ---- Mutations (server only) ----

	/** Adds Count of ItemId: tops up existing stacks first, then fills empty slots. All or nothing. */
	EDAInventoryResult AddItem(const FDAItemCatalog& Catalog, FName ItemId, int32 Count);

	/**
	 * Removes Count of ItemId from wherever it is held, last slots first. All or nothing.
	 * Unmarked copies go before marked ones, so spending "a sword" (a recipe input, a sell order) never takes the
	 * masterwork when a plain one is there.
	 */
	EDAInventoryResult RemoveItem(FName ItemId, int32 Count);

	/** Removes Count items from one slot. */
	EDAInventoryResult RemoveFromSlot(int32 SlotIndex, int32 Count);

	/**
	 * Moves Count items from one slot to another.
	 *  - Empty target: moves them (a partial count splits the stack).
	 *  - Same item in target: merges, if all of Count fits under the stack size.
	 *  - Different item in target: swaps the two slots, only when moving the whole source stack.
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
	 * Adds one slot's worth of items as they are. A marked stack (one non-stacking item with a mark) goes into the
	 * first empty slot with its mark; anything else is AddItem. A mark on an item that can stack, or on a count
	 * other than 1, is dropped rather than copied onto several items. All or nothing; same space and weight rules.
	 */
	EDAInventoryResult AddStack(const FDAItemCatalog& Catalog, const FDAInventorySlot& Stack);

	/** Adds Event to the mark of the item in SlotIndex. False (and no change) if the slot holds no marked item. */
	bool RecordProvenanceEvent(int32 SlotIndex, const FDAProvenanceEvent& Event);

private:
	static bool IsValidRequestCount(int32 Count) { return Count > 0 && Count <= MaxRequestCount; }
};
