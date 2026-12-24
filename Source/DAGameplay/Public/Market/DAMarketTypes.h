// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemProvenance.h"
#include "DAMarketTypes.generated.h"

/** Which side of the book an order is on. */
UENUM(BlueprintType)
enum class EDAMarketSide : uint8
{
	/** Wants to buy the item; coin is held in escrow. */
	Buy,
	/** Wants to sell the item; the items are held in escrow. */
	Sell,
};

/** Why a market operation did or did not happen. Every failed operation leaves accounts and the book untouched. */
UENUM(BlueprintType)
enum class EDAMarketResult : uint8
{
	Success,
	/** No market exists for that region. */
	UnknownRegion,
	/** The trader is not in that region's market (players can only trade where they stand). */
	WrongRegion,
	/** The item ID is not a known item definition. */
	UnknownItem,
	/** The unit price is zero, negative or above the region's cap. */
	InvalidPrice,
	/** The quantity is zero, negative or above the region's cap. */
	InvalidQuantity,
	/** The trader does not hold enough of the item to sell. */
	NotEnoughItems,
	/** The trader cannot pay the escrow or the listing fee. */
	NotEnoughCoins,
	/** The trader already has the most open orders this region allows. */
	TooManyOrders,
	/** No open order has that ID. */
	UnknownOrder,
	/** The order belongs to someone else. */
	NotOrderOwner,
	/** The order would trade against the same trader's own order. */
	SelfTrade,
	/** The trader ID is empty. */
	InvalidTrader,
	/** Nothing is waiting to be collected, or none of it fits. */
	NothingToCollect,
	/** Too many requests too quickly. */
	RateLimited,
	/** Called somewhere other than the server. */
	NoAuthority,
	/**
	 * The market is not open: saved orders are still loading, the saved data failed its checks on load, or
	 * this player's own saved record is not loaded. Appended last so saved enum values never shift.
	 */
	MarketClosed,
};

/** Who owns an order or a claim. */
UENUM(BlueprintType)
enum class EDATraderKind : uint8
{
	None,
	Player,
	Npc,
};

/**
 * A stable identity for anyone who trades: a player or an NPC record. The market stores this, never
 * an actor, so NPCs trade without being spawned and orders survive a player logging out.
 * Players: their unique net ID as a string. NPCs: whatever stable ID the NPC simulation gives them.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDATraderId
{
	GENERATED_BODY()

	FDATraderId() = default;
	FDATraderId(EDATraderKind InKind, FName InKey) : Kind(InKind), Key(InKey) {}

	static FDATraderId Player(FName Key) { return FDATraderId(EDATraderKind::Player, Key); }
	static FDATraderId Npc(FName Key) { return FDATraderId(EDATraderKind::Npc, Key); }

	/** Key prefix of the per-session fallback ID given to players with no online ID (offline play). */
	static constexpr const TCHAR* SessionKeyPrefix = TEXT("Session_");

	/**
	 * The fallback ID for a player with no online ID. Only valid for this server session: the same number can
	 * belong to someone else after a restart, so anything keyed by it must never be saved.
	 */
	static FDATraderId SessionFallback(int32 PlayerId);

	/** True for a SessionFallback ID. */
	bool IsSessionFallback() const;

	/** True if this ID is stable across server restarts, so records keyed by it may be saved. NPC IDs always are. */
	bool IsPersistable() const { return IsValid() && !IsSessionFallback(); }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	EDATraderKind Kind = EDATraderKind::None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	FName Key;

	bool IsValid() const { return Kind != EDATraderKind::None && !Key.IsNone(); }

	bool operator==(const FDATraderId& Other) const { return Kind == Other.Kind && Key == Other.Key; }
	bool operator!=(const FDATraderId& Other) const { return !(*this == Other); }

	friend uint32 GetTypeHash(const FDATraderId& Id)
	{
		return HashCombine(::GetTypeHash(static_cast<uint8>(Id.Kind)), GetTypeHash(Id.Key));
	}

	FString ToString() const;
};

/** One open limit order. Held by the server only; owners see their own through summaries. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketOrder
{
	GENERATED_BODY()

	/** Unique within its region's market. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	int64 OrderId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	FDATraderId Owner;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	FName ItemId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	EDAMarketSide Side = EDAMarketSide::Buy;

	/** Limit price per item, in the smallest coin. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	int64 UnitPrice = 0;

	/** Quantity when placed (after any immediate fills). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	int32 Quantity = 0;

	/** Quantity still open. A buy order holds UnitPrice x Remaining coin; a sell order holds Remaining items. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	int32 Remaining = 0;

	/** Time priority: lower was placed earlier. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	int64 Sequence = 0;

	/**
	 * Marks of the crafted copies among the items a sell order holds, at most Remaining of them. The book prices every
	 * unit alike, so this only makes sure a marked item comes out as the same item: plain units are sold first, then
	 * these in order. Saved beside the orders (FDASaveCodec), not in the ledger.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	TArray<FDAItemProvenance> Marks;

	/** Coin a buy order is holding right now. Zero for sell orders. */
	int64 GetEscrowedCoins() const { return Side == EDAMarketSide::Buy ? UnitPrice * Remaining : 0; }
};

/** One trade between a resting order and an incoming one. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketFill
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	FName ItemId;

	/** 0 if the buy was the incoming order and it filled completely without resting. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 BuyOrderId = 0;

	/** 0 if the sell was the incoming order and it filled completely without resting. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 SellOrderId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	FDATraderId Buyer;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	FDATraderId Seller;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int32 Quantity = 0;

	/** The resting order's price. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 UnitPrice = 0;

	/** Sales tax taken from the seller's proceeds. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 Tax = 0;

	/** True if the incoming order was the buy. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	bool bBuyerWasIncoming = false;
};

/** An item or coin waiting for a trader to collect it: proceeds, bought items and refunds. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketClaimItem
{
	GENERATED_BODY()

	FDAMarketClaimItem() = default;
	FDAMarketClaimItem(FName InItemId, int64 InCount, int32 InWear = 0) : ItemId(InItemId), Count(InCount), Wear(InWear) {}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	FName ItemId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	int64 Count = 0;

	/** Durability each has lost, 0 = as new. Always 0 in the regional markets, which take no worn goods and do not save this. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	int32 Wear = 0;

	/** Marks of the crafted copies among Count. The rest are plain. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	TArray<FDAItemProvenance> Marks;
};

/**
 * Everything the market is holding for one trader in one region. Filled by trades and cancels,
 * emptied by collecting. Lets a trade settle even when the other side is offline, has full bags or
 * is an NPC that is not loaded.
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketClaims
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	int64 Coins = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "Market")
	TArray<FDAMarketClaimItem> Items;

	bool IsEmpty() const { return Coins <= 0 && Items.IsEmpty(); }
	/** Worn or not. */
	int64 CountItem(FName ItemId) const;
	void AddCoins(int64 Amount);
	/** Only equally worn items share an entry. */
	void AddItem(FName ItemId, int64 Count, int32 Wear = 0);

	/** Marks belong to that many of the Count items. */
	void AddItem(FName ItemId, int64 Count, TConstArrayView<FDAItemProvenance> Marks = TConstArrayView<FDAItemProvenance>());
};

/** Region rules, set in data per region. All coin amounts are in the smallest coin. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketTuning
{
	GENERATED_BODY()

	/**
	 * Fee for listing an order, in basis points (100 = 1%) of the coin value of the part that rests on the book.
	 * Paid on placement, never refunded. Immediate fills pay no listing fee. Removed from the economy.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Market|Fees", meta = (ClampMin = "0", ClampMax = "10000"))
	int32 ListingFeeBasisPoints = 100;

	/** Smallest listing fee for any order that rests on the book. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Market|Fees", meta = (ClampMin = "0"))
	int64 MinListingFee = 0;

	/** Tax on each sale, in basis points of the sale value, taken from the seller's proceeds (rounded down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Market|Fees", meta = (ClampMin = "0", ClampMax = "10000"))
	int32 SalesTaxBasisPoints = 200;

	/** Most open orders one trader can have in this region. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Market|Limits", meta = (ClampMin = "1", ClampMax = "1000"))
	int32 MaxOrdersPerTrader = 50;

	/** Highest unit price allowed (also capped by FDARegionalMarket::HardMaxUnitPrice). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Market|Limits", meta = (ClampMin = "1"))
	int64 MaxUnitPrice = 1000000000;

	/** Largest quantity in one order (also capped by FDARegionalMarket::HardMaxQuantity). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Market|Limits", meta = (ClampMin = "1", ClampMax = "1000000"))
	int32 MaxOrderQuantity = 1000000;
};

/** What a trader asks for. Carries intent only; the market checks every field. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketOrderRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Market")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Market")
	EDAMarketSide Side = EDAMarketSide::Buy;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Market")
	int64 UnitPrice = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Market")
	int32 Quantity = 0;
};

/** What happened to a placed order. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketPlaceResult
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	EDAMarketResult Result = EDAMarketResult::Success;

	/** The resting order's ID, or 0 if it filled completely (or failed). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 OrderId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int32 FilledQuantity = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int32 RestingQuantity = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 ListingFee = 0;

	bool Succeeded() const { return Result == EDAMarketResult::Success; }
};

/** What a collect moved out of claims. Anything that did not fit stays waiting. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketCollectResult
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	EDAMarketResult Result = EDAMarketResult::Success;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 CoinsCollected = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	TArray<FDAMarketClaimItem> ItemsCollected;

	/** True if something is still waiting (bags full, purse full). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	bool bSomethingLeft = false;
};

/** Total open quantity at one price. Owners are never shown. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketPriceLevel
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 UnitPrice = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 Quantity = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int32 OrderCount = 0;
};

/** The top of one item's book in one region: what a client asks for instead of the whole book. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketItemSummary
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	FName RegionId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	FName ItemId;

	/** Best (highest) first. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	TArray<FDAMarketPriceLevel> Bids;

	/** Best (lowest) first. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	TArray<FDAMarketPriceLevel> Asks;

	/** 0 if the item has not traded here yet. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 LastTradePrice = 0;

	/** Items traded here since the market started. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 TradedQuantity = 0;
};

/** One row of a region's listing: an item with open orders and its best prices. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAMarketListing
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	FName ItemId;

	/** 0 when nobody is buying. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 BestBid = 0;

	/** 0 when nobody is selling. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 BestAsk = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Market")
	int64 LastTradePrice = 0;
};
