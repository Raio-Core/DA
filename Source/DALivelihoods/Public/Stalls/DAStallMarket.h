// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemTypes.h"
#include "Stalls/DAStallTypes.h"

class FDAMarketAccount;
class FDASkillCatalog;
class UDAItemDefinition;
struct FDATownTreasury;

/** Which items are crafted, and with which skill, read once from the recipes. */
class DALIVELIHOODS_API FDAStallGoods
{
public:
	/** Reads every recipe in RecipeIds. Skills may be null, which leaves the skill filter empty. */
	void Build(const FDAItemCatalog& Catalog, TConstArrayView<FName> RecipeIds, const FDASkillCatalog* Skills);

	bool IsCrafted(FName ItemId) const { return SkillByItem.Contains(ItemId); }
	/** The crafting skill that makes ItemId, or None. */
	FName GetSkill(FName ItemId) const { return SkillByItem.FindRef(ItemId); }

	static EDAStallCategory GetCategory(const UDAItemDefinition& Item);

	/** Durability left on an item of Mark's quality that has lost Wear, 0 to 100. 100 for things that never wear. */
	static float GetConditionPercent(const UDAItemDefinition& Item, int32 Wear, const FDAItemProvenance& Mark = FDAItemProvenance());

private:
	/** Every crafted item. The value is None when no skill is trained by making it. */
	TMap<FName, FName> SkillByItem;
};

/** A sale that just happened, for telling the seller and for logs. */
struct DALIVELIHOODS_API FDAStallSale
{
	FName Town;
	FDATraderId Seller;
	FName ItemId;
	int32 Quantity = 0;
	/** What the buyer paid. Price = Takings + Tax, always. */
	int64 Price = 0;
	int64 Tax = 0;
	int64 Takings = 0;
	bool bSoldOut = false;
};

/**
 * Every town's stalls as plain data: the listings, the goods inside them, and what waits for players to collect.
 *
 *  - Listing goods takes them out of the seller's bags, with the fee. All or nothing.
 *  - A buyer pays the asking price and gets the goods at once. The tax goes to the town's treasury and the rest waits for
 *    the seller in that town, so a sale never needs the seller to be online or to have room.
 *  - Worn gear is sold as it is: its wear is in the listing, buyers see it, and it goes with the goods wherever they end up.
 *  - So do the maker's mark and quality of crafted gear. Each marked copy is a listing of its own, so buyers know exactly
 *    which one they get, and a plain listing never takes a marked copy.
 *  - Goods taken down or run out wait in the town they were listed in. Nothing is ever carried between towns: hauling
 *    goods to where they sell is part of the game.
 *  - No coin is made or lost: what the buyer pays is the seller's takings plus the tax.
 *
 * No world or actor. UDAStallSubsystem holds one on the server, and tests drive it directly. Server only.
 */
class DALIVELIHOODS_API FDAStallMarket
{
public:
	/**
	 * Lists goods in Town at the first stall with room (or the seller's own). Only goods worn by exactly Wear are taken, so
	 * the seller never lists a better or worse one than they picked. A crafted copy is named by its mark's InstanceId in Copy,
	 * with Quantity 1; its wear is read from the item and Wear is ignored. Without Copy only unmarked goods are taken. OutSink is the part of the fee that left the game.
	 */
	EDAStallResult Post(const FDAItemCatalog& Catalog, const FDAStallGoods& Goods, const FDAStallRules& Rules, FDATownTreasury& Treasury,
		FDAMarketAccount& Seller, const FString& SellerName, FName Town, FName ItemId, int32 Quantity, int64 UnitPrice, int32 Wear,
		int64& OutListingId, int64& OutFee, int64& OutSink, const FGuid& Copy = FGuid());

	/** Buys from a listing in Town, where the buyer stands. */
	EDAStallResult Buy(const FDAStallRules& Rules, FDATownTreasury& Treasury, FDAMarketAccount& Buyer, FName Town, int64 ListingId,
		int32 Quantity, FDAStallSale& OutSale);

	/** Takes a listing down. Its goods wait in the town it was in. */
	EDAStallResult Cancel(const FDATraderId& Trader, int64 ListingId, FDAStallListing& OutListing);

	/** Moves as much of what waits for the trader in Town as fits. The rest keeps waiting. */
	EDAStallResult Collect(FDAMarketAccount& Trader, FName Town, FDAMarketCollectResult& OutCollected);

	/** Runs the clock on by WorldHours and takes down what has run out. Returns the listings that ended. */
	TArray<FDAStallListing> AdvanceTime(const FDAItemCatalog& Catalog, double WorldHours);

	// ---- Queries ----

	/** Offset is clamped to the last page. Viewer marks the rows that are theirs. */
	FDAStallPage Browse(const FDAItemCatalog& Catalog, const FDAStallGoods& Goods, const FDAStallQuery& Query, const FDATraderId& Viewer, int32 PageSize) const;

	FDAStallOwnerView GetOwnerView(const FDAStallRules& Rules, const FDATraderId& Trader, FName Town) const;

	const FDAStallListing* Find(int64 ListingId) const { return Listings.Find(ListingId); }
	const FDAMarketClaims* FindWaiting(const FDATraderId& Trader, FName Town) const;
	int32 NumListings() const { return Listings.Num(); }
	int32 NumListingsOf(const FDATraderId& Trader) const;
	/** Players with goods up in Town. */
	int32 NumSellers(FName Town) const;
	/** Who sells at each stall in Town: stall number to names, sorted. */
	TMap<int32, TArray<FString>> GetKeepers(FName Town) const;

	/** Coin waiting for sellers, in every town. */
	int64 GetWaitingCoins() const;
	/** ItemId in listings and waiting to be collected, in every town. */
	int64 CountGoods(FName ItemId) const;

	// ---- Saving ----

	/** Everything owned by an ID that lasts across restarts. A session-only player's goods are left out, like their bags. */
	void Write(TArray<uint8>& OutData) const;
	/** Reads every version up to SectionVersion. All or nothing: on failure this market is unchanged and OutError says why. */
	bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);

	static const FName SectionId;
	/** 2: listings and waiting goods have wear. 3: and maker's marks. */
	static constexpr uint32 SectionVersion = 3;

private:
	/** The seller's own stall in Town, else the one with fewest sellers, or INDEX_NONE when all are full. */
	int32 PickStall(const FDAStallRules& Rules, const FDATraderId& Seller, FName Town) const;
	FDAStallRow MakeRow(const FDAStallListing& Listing, const FDATraderId& Viewer) const;
	FDAMarketClaims& WaitingFor(const FDATraderId& Trader, FName Town) { return Waiting.FindOrAdd(Town).FindOrAdd(Trader); }

	TMap<int64, FDAStallListing> Listings;
	/** By town, then by trader. */
	TMap<FName, TMap<FDATraderId, FDAMarketClaims>> Waiting;
	/** Never reused, so a buyer can't be sold something other than what they saw. */
	int64 NextListingId = 1;
};
