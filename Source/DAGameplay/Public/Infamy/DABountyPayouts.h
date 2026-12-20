// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DAInfamyLedger.h"

/** Coins the server owes a player from bounties because the bank couldn't take them yet (offline, purse full). */
struct DAGAMEPLAY_API FDAOwedBountyPayment
{
	FDAPlayerKey Player;
	int64 Amount = 0;
	EDABountyCoinReason Reason = EDABountyCoinReason::BountyRewardMinted;
};

/** What paying one kill's claims moved, claim by claim (same order as FDAKillResolution::Claims). */
struct DAGAMEPLAY_API FDABountyClaimPayout
{
	/** Coins the hunter earned per claim: escrow, minted reward and any forfeit. Paid now or kept owed. */
	TArray<int64> EarnedPerClaim;
	/** Coins taken from the target as the forfeit (0 when none). */
	int64 ForfeitTaken = 0;
};

/**
 * Every bounty coin movement, as plain data so the whole flow is testable without a world: escrow when a player
 * posts a bounty, payouts when a kill claims bounties, refunds when player bounties expire, and the list of payments
 * the bank refused (kept owed and retried). UDAInfamySubsystem owns one and passes its coin bank in.
 *
 * Coins are never created or destroyed here except for the minted reward of an automatic bounty. Every coin taken
 * from a player is either on the board (escrow), in a wallet, or in Owed; Owed is saved with the infamy section so a
 * restart doesn't lose it.
 */
struct DAGAMEPLAY_API FDABountyPayouts
{
	TArray<FDAOwedBountyPayment> Owed;

	/** Gives Amount to Player through Bank. True when paid now; otherwise it is kept owed (nothing is lost). */
	bool Pay(IDABountyCoinBank* Bank, const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason);

	/** Retries every owed payment. Returns how many were paid. */
	int32 PayOwed(IDABountyCoinBank* Bank);

	int64 GetOwedCoins(const FDAPlayerKey& Player) const;
	int64 GetTotalOwed() const;

	/**
	 * Funder puts Coins on Target. Checks the ledger's rules, then takes the coins from the funder, and only then
	 * puts the bounty up. If the board refuses after the coins left, they go straight back (or are kept owed).
	 * OutBountyId is set on success.
	 */
	EDAPostBountyResult PostPlayerBounty(FDAInfamyLedger& Ledger, IDABountyCoinBank* Bank, const FDAPlayerKey& Funder, const FDAPlayerKey& Target,
		int64 Coins, double Now, const FDAInfamyRules& Rules, int64* OutBountyId = nullptr);

	/**
	 * Pays the claims of one resolved kill to their hunters: escrow, minted reward and, with the first automatic bounty
	 * claimed, TargetForfeitBasisPoints of the victim's coins (taken all-or-nothing from the victim first).
	 */
	FDABountyClaimPayout PayClaims(const FDAKillResolution& Result, const FDAPlayerKey& Victim, IDABountyCoinBank* Bank);

	/** Refunds the escrow of expired player bounties to their funders. Returns the coins refunded or kept owed. */
	int64 RefundExpired(const TArray<FDABounty>& Expired, IDABountyCoinBank* Bank);

	/** Coins * BasisPoints / 10000, rounded down, without overflowing int64. */
	static int64 ApplyBasisPoints(int64 Coins, int32 BasisPoints);
};
