// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemTypes.h"
#include "Misc/Optional.h"
#include "DAInventory.generated.h"

/** One inventory slot: an item ID, how many, and how worn they are. Empty when Count is 0. */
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

	bool IsEmpty() const { return Count <= 0 || ItemId.IsNone(); }
	void Clear() { ItemId = NAME_None; Count = 0; Wear = 0; }

	bool operator==(const FDAInventorySlot& Other) const { return ItemId == Other.ItemId && Count == Other.Count && Wear == Other.Wear; }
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
	int32 CountItem(FName ItemId) const { return CountMatching(ItemId, {}); }

	/** Total of ItemId that is as new. Traders deal only in these: they keep goods by ID, which would forget the wear. */
	int32 CountUnwornItem(FName ItemId) const { return CountMatching(ItemId, 0); }

	/** Total of ItemId worn by exactly Wear (0 = as new). For trade that keeps the wear and shows it. */
	int32 CountWornItem(FName ItemId, int32 Wear) const { return CountMatching(ItemId, Wear); }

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

	/** Removes Count of ItemId from wherever it is held, last slots first, worn or not. All or nothing. */
	EDAInventoryResult RemoveItem(FName ItemId, int32 Count) { return RemoveMatching(ItemId, Count, {}); }

	/** RemoveItem that only takes items that are as new. For anything that keeps the item by ID and count alone. */
	EDAInventoryResult RemoveUnwornItem(FName ItemId, int32 Count) { return RemoveMatching(ItemId, Count, 0); }

	/** RemoveItem that only takes items worn by exactly Wear. The caller must keep Wear with them. */
	EDAInventoryResult RemoveWornItem(FName ItemId, int32 Count, int32 Wear) { return RemoveMatching(ItemId, Count, Wear); }

	/** Moves Count of ItemId from one inventory to another, last slots first, each keeping its wear. All or nothing across both. */
	static EDAInventoryResult Transfer(const FDAItemCatalog& Catalog, FDAInventory& From, FDAInventory& To, FName ItemId, int32 Count);

	/** Removes Count items from one slot. */
	EDAInventoryResult RemoveFromSlot(int32 SlotIndex, int32 Count);

	/**
	 * Moves Count items from one slot to another.
	 *  - Empty target: moves them (a partial count splits the stack).
	 *  - Same item in target, equally worn: merges, if all of Count fits under the stack size.
	 *  - Different item (or wear) in target: swaps the two slots, only when moving the whole source stack.
	 */
	EDAInventoryResult MoveItem(const FDAItemCatalog& Catalog, int32 FromSlot, int32 ToSlot, int32 Count);

	/** Removes ToRemove, then adds ToAdd, as one step. The base of crafting, trades and NPC production. */
	EDAInventoryResult Exchange(const FDAItemCatalog& Catalog, TConstArrayView<FDAItemAmount> ToRemove, TConstArrayView<FDAItemAmount> ToAdd);

	/** Consumes the recipe's inputs and produces its outputs. Timing is the caller's job. */
	EDAInventoryResult Craft(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe);

private:
	/** Wear unset = any. */
	int32 CountMatching(FName ItemId, TOptional<int32> Wear) const;
	EDAInventoryResult RemoveMatching(FName ItemId, int32 Count, TOptional<int32> Wear);
	static bool IsValidRequestCount(int32 Count) { return Count > 0 && Count <= MaxRequestCount; }
};
