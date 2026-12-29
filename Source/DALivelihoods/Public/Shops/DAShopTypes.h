// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Items/DAItemProvenance.h"
#include "DAShopTypes.generated.h"

/** The answer to a shop request. Anything but Ok left every purse and bag exactly as it was. */
UENUM(BlueprintType)
enum class EDAShopResult : uint8
{
	Ok,
	/** Shops are off on this server, or the simulation is not running. */
	Disabled,
	UnknownNpc,
	NotAlive,
	/** This NPC does not keep a shop. */
	NotAShop,
	/** Outside the shop's hours (world time). */
	Closed,
	/** The NPC remembers this player killing, beating or robbing someone and will not deal with them. */
	Refused,
	/** Walk up to them first. */
	OutOfRange,
	/** They do not deal in that item at all. */
	NotTraded,
	/** They do not hold that many above what they keep for themselves. */
	NotEnoughStock,
	/** They do not want (that many of) that item. */
	NotWanted,
	/** The player cannot pay. */
	CannotAfford,
	/** The NPC cannot pay: its own purse, above what it keeps back, is too thin. */
	ShopCannotAfford,
	/** The player's bag has no room for it, or the player does not hold what they offered. */
	NoRoom,
	MissingItems,
	/** The NPC has no room for it. */
	ShopNoRoom,
	BadCount,
	/** The price moved past the limit the player sent (someone else traded first). Nothing happened; look again. */
	PriceChanged,
	TooFrequent,
	/** Haggling: the dice went against the customer. Prices stay as they are and the shopkeeper won't hear more for a while. */
	HaggleLost,
	/** Haggling: already settled or already refused a little while ago. */
	HaggleTooSoon,
	/** The customer's renown with the shopkeeper's power is too low (see UDARenownSettings). */
	NotWelcome,
};

/** One crafted copy with a maker's mark, traded on its own at a price for its quality. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAShopCopy
{
	GENERATED_BODY()

	/** Its InstanceId names it in a request. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FDAItemProvenance Mark;

	/** What it costs the player, or what the NPC pays. 0 = the NPC does not want it now. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int64 Price = 0;
};

/**
 * What a won haggle tells a customer about one line. It changes no price: the shopkeeper talks shop, and a better
 * haggler hears more (Depth). Everyone pays the same; a haggler just knows more about whether to buy here or elsewhere.
 */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAShopIntel
{
	GENERATED_BODY()

	/** 0 = nothing told; 1 = where the price comes from; 2 = also how it will move; 3 = also prices in other regions. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 Depth = 0;

	/** The price the shop works from before its markup and stock. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int64 ReferencePrice = 0;

	/** True when ReferencePrice follows the regional market's last trade; false when it is the shop's own base price. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bFromMarket = false;

	/** Depth 2: units the shop can still sell before its price starts to climb with scarcity (0 = already climbing). */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 UnitsBeforeDearer = 0;

	/** Depth 2: how much less the shop will offer for each further unit it buys now (0 = it buys none, or the offer holds). */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int64 OfferStepDown = 0;

	/** Depth 3: the other region with the best price for this item, and its best bid and ask there (0 = none). */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FName BestRegion;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int64 BestBidElsewhere = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int64 BestAskElsewhere = 0;
};

/** One line of a shop as its customer sees it. Prices are for the next single unit; buying more costs more each unit. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAShopEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FName ItemId;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FText DisplayName;

	/** Plain units (no maker's mark) the NPC will sell now. 0 = none to spare. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 ForSale = 0;

	/** What the next unit costs the player. 0 when none is for sale. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int64 SellPrice = 0;

	/** Units the NPC would buy now. 0 = does not want any. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 Wanted = 0;

	/** What the NPC pays for the next unit. 0 when it wants none. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int64 BuyPrice = 0;

	/** How many plain ones, as new, the customer carries, so the screen can offer to sell them. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 PlayerHas = 0;

	/** Marked copies the NPC will sell now, any one of them. Empty when it has none to spare. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TArray<FDAShopCopy> CopiesForSale;

	/** Marked copies, as new, the customer carries. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TArray<FDAShopCopy> PlayerCopies;

	/** What this customer has learned by haggling here. Depth 0 when they have learned nothing. Prices above are the same for all. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FDAShopIntel Intel;
};

/** A shop as one customer sees it. Built on the server from the NPC's real stock and purse; carries no authority. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAShopView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FDANpcId Npc;

	/** "Edda Wainwright, Wyrdkin tanner". */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	FText NpcTitle;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bOpen = false;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	float OpenHour = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	float CloseHour = 0.f;

	/** They remember this customer's kindness: they talk more freely (haggles are rolled with advantage). Prices are unchanged. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bFriend = false;

	/** This customer won a haggle here: the lines carry what they were told, for this many real seconds more. 0 = nothing. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	float IntelSecondsLeft = 0.f;

	/** Coin the NPC can spend on buying from the customer right now. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int64 ShopCoins = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	TArray<FDAShopEntry> Entries;
};

/** Running totals of coin and goods moved through NPC shops, for the economy dashboard. */
struct FDAShopLedger
{
	/** Player coin that went into NPC purses (players buying). */
	int64 CoinToNpcs = 0;
	/** NPC coin that went to players (NPCs buying). */
	int64 CoinToPlayers = 0;
	int64 UnitsSoldToPlayers = 0;
	int64 UnitsBoughtFromPlayers = 0;
	int32 Trades = 0;
	int32 Refusals = 0;
};
