// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Guilds/DAGuildTypes.h"
#include "Infamy/DABountyBoard.h"

class UDAWalletComponent;
class UWorld;

/**
 * Pays bounty coins through the wallets on connected players' player states (the regional-markets coin).
 *
 * Server only and all-or-nothing, as IDABountyCoinBank requires. A player who is not connected has no wallet to
 * touch, so GiveCoins and TakeCoins return false and the infamy subsystem keeps the reward owed and retries later.
 * Nothing here trusts a client: the keys come from the server's own ledger, and wallets only change on the server.
 * A connected player whose save isn't loaded or isn't written (loading, failed load, second login with the same ID,
 * session-only ID while saving runs) is treated as not connected too, so coin never moves between saved world data
 * and a wallet that won't be saved with it.
 */
class DAGAMEPLAY_API FDAWalletBountyBank : public IDABountyCoinBank
{
public:
	/** Looks up the wallet of a connected player. Returns null when they aren't connected. */
	using FWalletLookup = TFunction<UDAWalletComponent*(const FDAPlayerKey&)>;

	/** Looks players up in InWorld's game state. */
	explicit FDAWalletBountyBank(UWorld* InWorld);

	/** For tests and other worlds: look wallets up however you like. */
	explicit FDAWalletBountyBank(FWalletLookup InLookup);

	virtual int64 GetCoins(const FDAPlayerKey& Player) const override;
	virtual bool TakeCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason) override;
	virtual bool GiveCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason) override;

	/** The connected player's wallet, or null. */
	UDAWalletComponent* FindWallet(const FDAPlayerKey& Player) const { return Lookup ? Lookup(Player) : nullptr; }

private:
	FWalletLookup Lookup;
};

/**
 * Moves coins between connected players' wallets and guild treasuries (IDAGuildCoinBank), on the same wallets.
 *
 * Treasury coins only survive a restart when guilds are saved, so every call is refused unless IsSafe says saving
 * is running. Offline players have no wallet: GiveToPlayer returns false and the treasury keeps the coins.
 */
class DAGAMEPLAY_API FDAWalletGuildBank : public IDAGuildCoinBank
{
public:
	using FWalletLookup = FDAWalletBountyBank::FWalletLookup;

	FDAWalletGuildBank(FWalletLookup InLookup, TFunction<bool()> InIsSafe);
	FDAWalletGuildBank(UWorld* InWorld, TFunction<bool()> InIsSafe);

	virtual bool TakeFromPlayer(const FDAPlayerKey& Player, int64 Amount) override;
	virtual bool GiveToPlayer(const FDAPlayerKey& Player, int64 Amount) override;

private:
	FDAWalletBountyBank Wallets;
	TFunction<bool()> IsSafe;
};

