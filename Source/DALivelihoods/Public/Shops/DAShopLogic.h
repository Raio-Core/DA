// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcArchetype.h"
#include "Misc/Guid.h"
#include "Shops/DAShopTypes.h"

class FDAItemCatalog;
struct FDAInventory;
struct FDANpcRecord;

/**
 * NPC shopkeeping as pure functions over an NPC record and a player's bag and coin, so every rule is testable without
 * a world. UDAShopSubsystem runs them on copies and commits only on Ok.
 *
 * The rules:
 *  - A shop deals only in its archetype's trade goods. It sells what it holds above max(KeepStock, BuyUpTo) (the stock
 *    it keeps to eat and work with, the same line its market trading draws) and buys up to BuyUpTo. So it never both
 *    sells and buys the same item at once, and a player can't pump coin out of one shop by trading back and forth.
 *  - Every unit is priced on its own from a reference price: the good's BasePrice, or the regional market's last trade
 *    held inside the good's MinSell..MaxBuy band. Selling, the price climbs as the NPC's spare stock runs down;
 *    buying, the price falls as the NPC's stock fills up. A bulk deal costs the sum of its units.
 *  - One price for everyone: nothing about the customer (skill, renown, friendship, guild, infamy) changes what a unit
 *    costs or pays. At one shop at one moment every customer sees the same numbers, so players can't team up to buy
 *    through whoever gets the best price. Prices move only with the NPC's stock, the regional market and quality.
 *    Haggling and friendship give information and other non-price help instead (UDAShopSubsystem).
 *  - A crafted copy with a maker's mark trades one at a time, named by its mark's InstanceId (the Copy argument), at the
 *    next unit's price for its quality (FDAQualityEffects::Price), and keeps its mark in the NPC's bag until it is sold on
 *    (FDAItemProvenanceRules::SoldOnByTrader). It counts towards
 *    what the NPC holds like any other. A request without a Copy never takes a marked one, from either side.
 *  - Coin and goods only move between the two sides: player coin into the NPC's purse, NPC coin (above its
 *    CoinReserve) to the player. Nothing is minted or destroyed.
 */
struct DALIVELIHOODS_API FDAShopLogic
{
	/** Hard cap on one trade, so a bad request can't make the price loop run long. */
	static constexpr int32 MaxUnitsPerTrade = 1000;

	/** True if a shop with these hours is open at WorldHour (0..24). Equal hours mean always open; CloseHour below OpenHour wraps midnight. */
	static bool IsOpen(const FDANpcShopPolicy& Policy, float WorldHour);

	static const FDANpcTradeGood* FindGood(const UDANpcArchetype& Archetype, FName ItemId);

	/** The price a shop works from: MarketLastPrice held inside the good's band, or BasePrice when the market has none (0). */
	static int64 ReferencePrice(const FDANpcTradeGood& Good, int64 MarketLastPrice);

	/** Units held back for the NPC's own use: max(KeepStock, BuyUpTo). */
	static int32 KeepBack(const FDANpcTradeGood& Good);

	/** Units the NPC will sell when it holds Held. */
	static int32 ForSale(const FDANpcTradeGood& Good, int32 Held);

	/** Units the NPC would buy when it holds Held. Ignores coin and room; see PlayerSells. */
	static int32 Wanted(const FDANpcTradeGood& Good, int32 Held);

	/** What the NPC asks for one unit when it has SpareBefore units for sale (SpareBefore >= 1). Never below 1. */
	static int64 UnitSellPrice(const FDANpcShopPolicy& Policy, int64 RefPrice, int32 SpareBefore);

	/** What the NPC pays for one unit when it holds HeldBefore and wants up to BuyUpTo (HeldBefore < BuyUpTo). Never below 1. */
	static int64 UnitBuyPrice(const FDANpcShopPolicy& Policy, int64 RefPrice, int32 HeldBefore, int32 BuyUpTo);

	/** Total for a customer buying Count units, or -1 if the NPC does not have that many to spare. */
	static int64 QuotePlayerBuys(const FDANpcShopPolicy& Policy, const FDANpcTradeGood& Good, int64 RefPrice, int32 Held, int32 Count);

	/** Total the NPC pays for Count units, or -1 if it does not want that many. */
	static int64 QuotePlayerSells(const FDANpcShopPolicy& Policy, const FDANpcTradeGood& Good, int64 RefPrice, int32 Held, int32 Count);

	/** Coin the NPC may spend buying from players: everything above its trade CoinReserve. */
	static int64 SpendableCoins(const UDANpcArchetype& Archetype, const FDANpcRecord& Npc);

	/**
	 * The player buys Count of ItemId from Npc. On Ok: Npc loses the items and gains OutTotal coin, PlayerBag gains the
	 * items and PlayerCoins loses OutTotal. On anything else nothing changed. MaxTotal > 0 refuses (PriceChanged) a
	 * total above it. Does not check hours, range or grudges: the caller does.
	 */
	static EDAShopResult PlayerBuys(const FDAItemCatalog& Catalog, const UDANpcArchetype& Archetype, FDANpcRecord& Npc,
		FDAInventory& PlayerBag, int64& PlayerCoins, FName ItemId, int32 Count, int64 RefPrice, int64 MaxTotal, int64& OutTotal, const FGuid& Copy = FGuid());

	/**
	 * The player sells Count of ItemId to Npc. On Ok: the items move from PlayerBag to Npc, and OutTotal coin moves from
	 * Npc to PlayerCoins. MinTotal > 0 refuses (PriceChanged) a total below it. PlayerCoinRoom is how much more the
	 * player's purse can take.
	 */
	static EDAShopResult PlayerSells(const FDAItemCatalog& Catalog, const UDANpcArchetype& Archetype, FDANpcRecord& Npc,
		FDAInventory& PlayerBag, int64& PlayerCoins, int64 PlayerCoinRoom, FName ItemId, int32 Count, int64 RefPrice, int64 MinTotal, int64& OutTotal,
		const FGuid& Copy = FGuid());

	/**
	 * The shop's lines for one customer, in the archetype's order. PlayerBag may be null (it only fills what the customer
	 * carries; prices never depend on who is asking). MarketPrice gives the regional market's last price for an item
	 * (0 if none).
	 */
	static void BuildEntries(const UDANpcArchetype& Archetype, const FDANpcRecord& Npc, const FDAInventory* PlayerBag,
		TFunctionRef<int64(FName)> MarketPrice, TArray<FDAShopEntry>& OutEntries);

	/**
	 * What a won haggle tells the customer about one line, by how well it went (Depth 1..3): the price the shop works
	 * from and where it comes from; then how many units before its price climbs or its offer sinks; then the best
	 * price for the item in the other regions (BestElsewhere gives region and price, both empty when unknown).
	 */
	static FDAShopIntel MakeIntel(const UDANpcArchetype& Archetype, const FDANpcRecord& Npc, const FDANpcTradeGood& Good, int64 MarketLastPrice,
		int32 Depth, TFunctionRef<void(FName /*ItemId*/, FName& /*OutRegion*/, int64& /*OutBestBid*/, int64& /*OutBestAsk*/)> BestElsewhere);
};
