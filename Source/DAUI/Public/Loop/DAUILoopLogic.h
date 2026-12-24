// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemTypes.h"
#include "Merchant/DAMerchantTypes.h"

struct FDAInventory;
class UDARecipeDefinition;

/** One item a recipe takes or gives, with how many the player has. */
struct DAUI_API FDAUIRecipePart
{
	FName ItemId;
	int32 Need = 0;
	int32 Have = 0;
};

/** One row of the crafting window. */
struct DAUI_API FDAUIRecipeRow
{
	FName RecipeId;
	TArray<FDAUIRecipePart> Inputs;
	TArray<FDAUIRecipePart> Outputs;
	float Seconds = 0.f;
	/** How many times the player could make it from what they carry (ignoring bag room). */
	int32 TimesFromStock = 0;
	/** The inventory rules say it can be crafted now (inputs held and outputs fit). */
	bool bCanCraft = false;
	/** Why not, when bCanCraft is false. */
	EDAInventoryResult Blocker = EDAInventoryResult::Success;
};

/** One row of the merchant window: what the player could do with this line right now. */
struct DAUI_API FDAUIMerchantRow
{
	int32 LineIndex = INDEX_NONE;
	FName ItemId;
	int64 BuyPrice = 0;
	int64 SellPrice = 0;
	/** Plain units on the shelf; marked copies get rows of their own. */
	int32 Stock = 0;
	int32 MaxStock = 0;
	int32 PlayerHas = 0;
	/** Most units the player could buy now: shelf, coin. */
	int32 MaxPlayerBuy = 0;
	/** Most units the player could sell now: what they carry, shelf room, the merchant's purse. */
	int32 MaxPlayerSell = 0;
};

/** One change to the player's bag, for the "+3 Log" feed. */
struct DAUI_API FDAUIItemDelta
{
	FName ItemId;
	int32 Delta = 0;
};

/** Screen logic for the first playable loop, as pure functions so it is testable without widgets. */
namespace DAUILoopLogic
{
	/** The crafting row for Recipe against the player's bag. */
	DAUI_API FDAUIRecipeRow MakeRecipeRow(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe, const FDAInventory& Bag);

	/**
	 * The merchant row for one line. MerchantCoins is the purse the merchant can pay from; MaxUnitsPerTrade caps both
	 * directions. Nothing here is authoritative: the server checks again.
	 */
	DAUI_API FDAUIMerchantRow MakeMerchantRow(int32 LineIndex, const FDAMerchantLine& Line, int32 PlayerHas, int64 PlayerCoins, int64 MerchantCoins, int32 MaxUnitsPerTrade);

	/** Item counts in a bag, keyed by item. */
	DAUI_API TMap<FName, int32> CountItems(const FDAInventory& Bag);

	/** What changed between two count maps, gains before losses, then by item name. Unchanged items are left out. */
	DAUI_API TArray<FDAUIItemDelta> DiffCounts(const TMap<FName, int32>& Before, const TMap<FName, int32>& After);

	/** Seconds left of a loot claim, from the container's ExclusiveUntilServerTime and the server time now; 0 when open. */
	DAUI_API int32 ClaimSecondsLeft(double ExclusiveUntilServerTime, double ServerNow);
}
