// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DABountyBoard.h"

class UDAWalletComponent;
class UWorld;

/**
 * Pays bounty coins through the wallets on connected players' player states (the regional-markets coin).
 *
 * Server only and all-or-nothing, as IDABountyCoinBank requires. A player who is not connected has no wallet to
 * touch, so GiveCoins and TakeCoins return false and the infamy subsystem keeps the reward owed and retries later.
 * Nothing here trusts a client: the keys come from the server's own ledger, and wallets only change on the server.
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

private:
	FWalletLookup Lookup;
};
