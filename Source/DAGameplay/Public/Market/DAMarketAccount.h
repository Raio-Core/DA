// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemTypes.h"
#include "Market/DAMarketTypes.h"

struct FDACoinPurse;
struct FDAInventory;

/**
 * The goods and coin a trader brings to the market. The market only touches a trader through this, so a
 * player (inventory and wallet components) and an NPC record (plain structs) trade by exactly the same rules.
 *
 * Contract for implementers: each mutating call either fully succeeds or changes nothing. The market checks
 * with the query calls first and rolls back its own steps if a later one fails, so escrow is all or nothing.
 * Server only.
 */
class DAGAMEPLAY_API FDAMarketAccount
{
public:
	virtual ~FDAMarketAccount() = default;

	virtual FDATraderId GetTraderId() const = 0;

	virtual int32 CountItem(FName ItemId) const = 0;
	virtual EDAInventoryResult CanAddItem(FName ItemId, int32 Count) const = 0;
	virtual EDAInventoryResult AddItem(FName ItemId, int32 Count) = 0;
	/** Adds one crafted item with its maker's mark. */
	virtual EDAInventoryResult AddMarkedItem(FName ItemId, const FDAItemProvenance& Mark) = 0;
	/** The marks of any crafted copies among the items taken are added to OutMarks. */
	virtual EDAInventoryResult RemoveItem(FName ItemId, int32 Count, TArray<FDAItemProvenance>& OutMarks) = 0;

	virtual int64 GetCoins() const = 0;
	/** How much more coin the account can hold. */
	virtual int64 GetCoinRoom() const = 0;
	virtual bool AddCoins(int64 Amount) = 0;
	virtual bool RemoveCoins(int64 Amount) = 0;
};

/**
 * An account over plain data: an FDAInventory and an FDACoinPurse. This is how the server NPC simulation
 * (and tests) trade without spawning anything. The referenced structs must outlive the account.
 */
class DAGAMEPLAY_API FDAInventoryMarketAccount : public FDAMarketAccount
{
public:
	FDAInventoryMarketAccount(const FDATraderId& InTraderId, FDAInventory& InInventory, FDACoinPurse& InPurse, const FDAItemCatalog& InCatalog)
		: TraderId(InTraderId), Inventory(InInventory), Purse(InPurse), Catalog(InCatalog)
	{
	}

	virtual FDATraderId GetTraderId() const override { return TraderId; }

	virtual int32 CountItem(FName ItemId) const override;
	virtual EDAInventoryResult CanAddItem(FName ItemId, int32 Count) const override;
	virtual EDAInventoryResult AddItem(FName ItemId, int32 Count) override;
	virtual EDAInventoryResult AddMarkedItem(FName ItemId, const FDAItemProvenance& Mark) override;
	virtual EDAInventoryResult RemoveItem(FName ItemId, int32 Count, TArray<FDAItemProvenance>& OutMarks) override;

	virtual int64 GetCoins() const override;
	virtual int64 GetCoinRoom() const override;
	virtual bool AddCoins(int64 Amount) override;
	virtual bool RemoveCoins(int64 Amount) override;

private:
	FDATraderId TraderId;
	FDAInventory& Inventory;
	FDACoinPurse& Purse;
	const FDAItemCatalog& Catalog;
};
