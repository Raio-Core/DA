// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Guilds/DAGuildRoster.h"

/**
 * Moves coins between a player and their guild's treasury, all or nothing, with no world or actor.
 *
 * UDAGuildSubsystem calls these after its own checks (server, the player's save state). Keeping the coin move here
 * means the rules that stop coins being duplicated or lost are tested directly, with a fake bank that can fail:
 *  - Every check that could refuse the request (amount, membership, rank, balance, overflow) runs before any coin
 *    moves, so the bank is never touched by a request that was going to fail anyway.
 *  - Deposit takes from the player first and credits the treasury second. Withdraw debits the treasury first and
 *    pays the player second. If the second step fails, the first is undone, so a failure leaves both sides as they
 *    were and a player can never end up holding coins the treasury still has.
 *  - The amount always comes from the request and is checked here; the player is always the server's own key for
 *    the connection, never a value a client sent.
 */
namespace DAGuildTreasury
{
	/**
	 * Player puts Coins from their own coins into their guild's treasury. Any member may deposit.
	 * Returns Ok, InvalidAmount, NotInGuild, NoCoinBank, CoinTransferFailed (the bank refused; nothing changed) or
	 * ServerError (the treasury refused after the take and the coins were given back).
	 */
	DAGAMEPLAY_API EDAGuildResult Deposit(FDAGuildRoster& Roster, IDAGuildCoinBank* Bank, const FDAPlayerKey& Player, int64 Coins,
		FDAGuildId* OutGuild = nullptr);

	/**
	 * Player takes Coins out of their guild's treasury into their own coins. Needs Rules.WithdrawRank.
	 * Returns Ok, InvalidAmount, NotInGuild, RankTooLow, NotEnoughTreasury, NoCoinBank or CoinTransferFailed (the
	 * player could not be paid, for example offline or at the coin cap; the treasury was refunded).
	 */
	DAGAMEPLAY_API EDAGuildResult Withdraw(FDAGuildRoster& Roster, IDAGuildCoinBank* Bank, const FDAPlayerKey& Player, int64 Coins,
		const FDAGuildRules& Rules, FDAGuildId* OutGuild = nullptr);
}
