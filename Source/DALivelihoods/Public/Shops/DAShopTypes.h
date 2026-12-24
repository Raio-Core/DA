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
	/** The customer's renown with the shopkeeper's power is too low (Project Settings > DarkAge Renown). */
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

	/** They remember this customer's kindness and take a little off. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	bool bFriend = false;

	/** What the customer's renown does to the prices below, in percent: above 0 is a discount, below 0 a surcharge. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	int32 RenownPercent = 0;

	/** This customer has won a haggle: the prices below already count it, for this many real seconds more. 0 = no bargain. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop")
	float BargainSecondsLeft = 0.f;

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
