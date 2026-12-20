// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guilds/DAGuildTreasury.h"
#include "DAGameplay.h"

EDAGuildResult DAGuildTreasury::Deposit(FDAGuildRoster& Roster, IDAGuildCoinBank* Bank, const FDAPlayerKey& Player, int64 Coins,
	FDAGuildId* OutGuild)
{
	if (Coins <= 0)
	{
		return EDAGuildResult::InvalidAmount;
	}
	const FDAGuildId GuildId = Roster.GetGuildOf(Player);
	const FDAGuild* Guild = Roster.FindGuild(GuildId);
	if (!Guild)
	{
		return EDAGuildResult::NotInGuild;
	}
	// Checked before the take so the credit below can't fail for this reason.
	if (Guild->Treasury > MAX_int64 - Coins)
	{
		return EDAGuildResult::InvalidAmount;
	}
	if (!Bank)
	{
		return EDAGuildResult::NoCoinBank;
	}
	if (OutGuild)
	{
		*OutGuild = GuildId;
	}

	// Take first, credit second, so a failed take can never leave coins in the treasury.
	if (!Bank->TakeFromPlayer(Player, Coins))
	{
		return EDAGuildResult::CoinTransferFailed;
	}
	if (Roster.AddToTreasury(GuildId, Coins) != EDAGuildResult::Ok)
	{
		// Unreachable with the checks above; if it ever happens, the player gets the coins back.
		if (!Bank->GiveToPlayer(Player, Coins))
		{
			UE_LOG(LogDAGameplay, Error, TEXT("Guilds: deposit of %lld by %s failed and the refund failed too; the coins are lost"),
				Coins, *Player.ToString());
		}
		return EDAGuildResult::ServerError;
	}
	return EDAGuildResult::Ok;
}

EDAGuildResult DAGuildTreasury::Withdraw(FDAGuildRoster& Roster, IDAGuildCoinBank* Bank, const FDAPlayerKey& Player, int64 Coins,
	const FDAGuildRules& Rules, FDAGuildId* OutGuild)
{
	FDAGuildId GuildId;
	const EDAGuildResult Check = Roster.CanWithdraw(Player, Coins, Rules, GuildId);
	if (Check != EDAGuildResult::Ok)
	{
		return Check;
	}
	if (!Bank)
	{
		return EDAGuildResult::NoCoinBank;
	}
	if (OutGuild)
	{
		*OutGuild = GuildId;
	}

	// Debit first, pay second, and put it back if the payment fails, so coins are never made from nothing.
	if (Roster.TakeFromTreasury(GuildId, Coins) != EDAGuildResult::Ok)
	{
		return EDAGuildResult::NotEnoughTreasury;
	}
	if (!Bank->GiveToPlayer(Player, Coins))
	{
		// The coins just left this treasury, so putting them back can't overflow.
		if (Roster.AddToTreasury(GuildId, Coins) != EDAGuildResult::Ok)
		{
			UE_LOG(LogDAGameplay, Error, TEXT("Guilds: withdrawal of %lld by %s failed and the treasury refund failed too; the coins are lost"),
				Coins, *Player.ToString());
		}
		return EDAGuildResult::CoinTransferFailed;
	}
	return EDAGuildResult::Ok;
}
