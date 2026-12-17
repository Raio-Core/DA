// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAInventory.h"
#include "Market/DAMarketTypes.h"

/**
 * What the server saves, as plain C++ data. No reflection: these are written field by field by FDASaveCodec,
 * so the on-disk layout is explicit, versioned and independent of UPROPERTY changes.
 *
 * Items are always stored by their stable item ID (the item asset's name), never by object or path.
 * Players are keyed by their persistable trader key (online unique ID); per-session fallback IDs are never saved.
 */

/**
 * An opaque, versioned block that another system adds to a record. This is how later systems plug in without
 * changing the player or world schema: equipment and Tether slots add a player section, the NPC simulation adds a
 * world section. Sections nobody on this server understands are kept and written back unchanged.
 */
struct DAGAMEPLAY_API FDASaveSection
{
	FName Id;
	uint32 Version = 0;
	TArray<uint8> Data;

	bool operator==(const FDASaveSection& Other) const { return Id == Other.Id && Version == Other.Version && Data == Other.Data; }
};

/** One player's saved state. */
struct DAGAMEPLAY_API FDAPlayerSaveRecord
{
	/** The player's trader key (FDATraderId::Key of a persistable player). */
	FString PlayerKey;

	/** Save order across the whole server. Higher is newer. Set when the record is written. */
	int64 Revision = 0;

	int64 SavedAtUnixSeconds = 0;

	/** Inventory slots in slot order, empty slots included. */
	TArray<FDAInventorySlot> Slots;

	int64 Coins = 0;

	TArray<FDASaveSection> Sections;

	const FDASaveSection* FindSection(FName Id) const;
};

/** Per-item trade statistics of one region's book. */
struct DAGAMEPLAY_API FDAMarketItemStats
{
	FName ItemId;
	int64 LastTradePrice = 0;
	int64 TradedQuantity = 0;
};

/** Everything waiting for one trader in one region. */
struct DAGAMEPLAY_API FDAMarketClaimsEntry
{
	FDATraderId Trader;
	FDAMarketClaims Claims;
};

/**
 * Totals written next to a market's orders and claims, computed from the live market at save time.
 * On load they are computed again from the orders and claims read back; any difference means the file was
 * damaged or edited, and the region is not opened. Item lists are sorted by item ID.
 */
struct DAGAMEPLAY_API FDAMarketLedger
{
	int32 OrderCount = 0;

	/** Coin held by open buy orders: sum of UnitPrice x Remaining. */
	int64 EscrowedCoins = 0;

	/** Items held by open sell orders, per item. */
	TArray<FDAMarketClaimItem> EscrowedItems;

	/** Coin waiting in claims. */
	int64 ClaimCoins = 0;

	/** Items waiting in claims, per item. */
	TArray<FDAMarketClaimItem> ClaimItems;
};

/** One region's market. Books are rebuilt from the orders on load. */
struct DAGAMEPLAY_API FDAMarketSaveRecord
{
	FName RegionId;

	int64 NextOrderId = 1;
	int64 NextSequence = 1;
	int64 ListingFeesCollected = 0;
	int64 SalesTaxCollected = 0;

	/** Open orders, by placement order. */
	TArray<FDAMarketOrder> Orders;

	TArray<FDAMarketClaimsEntry> Claims;

	TArray<FDAMarketItemStats> ItemStats;

	FDAMarketLedger Ledger;
};

/**
 * The world checkpoint: every market, every online player and every player who logged out since the last one,
 * plus world sections, written as ONE file so they always come from the same moment.
 *
 * Why one file: a player's coin and the coin escrowed by their buy order move together. If the market and the
 * player were saved separately, a crash between the two writes would either duplicate that coin (market saved
 * with the order, player saved before placing it) or lose it. One atomic write rules that out.
 */
struct DAGAMEPLAY_API FDAWorldSaveRecord
{
	int64 Revision = 0;
	int64 SavedAtUnixSeconds = 0;

	TArray<FDAMarketSaveRecord> Markets;
	TArray<FDAPlayerSaveRecord> Players;
	TArray<FDASaveSection> Sections;

	const FDAMarketSaveRecord* FindMarket(FName RegionId) const;
	const FDAPlayerSaveRecord* FindPlayer(const FString& PlayerKey) const;
};
