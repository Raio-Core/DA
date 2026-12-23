// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Guilds/DAGuildTypes.h"

/**
 * Every guild on a server, as plain data with pure rules: founding, invites, ranks, leaving, removal, leadership,
 * disbanding and the treasury. No world, actor or coin is touched here. UDAGuildSubsystem feeds it validated
 * requests (the acting player is always the server's own key for the connection, never something a client named)
 * and the current UTC time. A player is in at most one guild.
 *
 * Anything that would break a running siege goes through a lock the territory map sets (IsSiegeLocked): a guild in
 * a declared or active siege can't disband, and its leader can't hand over and walk out mid-siege.
 */
struct DAGAMEPLAY_API FDAGuildRoster
{
	TMap<FDAGuildId, FDAGuild> Guilds;
	/** Which guild each player is in. Kept in step with Guilds. */
	TMap<FDAPlayerKey, FDAGuildId> MemberOf;
	TArray<FDAGuildInvite> Invites;
	/** When each player may next join or found a guild (UTC unix seconds), after leaving one. */
	TMap<FDAPlayerKey, int64> JoinCooldownUntil;
	int64 NextGuildId = 1;

	/** Set by the territory map: guilds that must not disband right now (declared or active siege). */
	TFunction<bool(const FDAGuildId&)> IsSiegeLocked;

	// ---- Queries ----

	const FDAGuild* FindGuild(const FDAGuildId& Id) const { return Guilds.Find(Id); }
	FDAGuild* FindGuild(const FDAGuildId& Id) { return Guilds.Find(Id); }
	FDAGuildId GetGuildOf(const FDAPlayerKey& Player) const;
	const FDAGuild* FindGuildOf(const FDAPlayerKey& Player) const;
	const FDAGuild* FindGuildByTag(const FString& Tag) const;

	/** The player's rank, or false when they are in no guild. */
	bool GetRank(const FDAPlayerKey& Player, EDAGuildRank& OutRank) const;

	/** True when both are valid, different players in the same guild. Feeds infamy's association check. */
	bool AreGuildmates(const FDAPlayerKey& A, const FDAPlayerKey& B) const;

	/** True when Player is in Guild at a rank of at least Rank. */
	bool HasRank(const FDAPlayerKey& Player, const FDAGuildId& Guild, EDAGuildRank Rank) const;

	const FDAGuildInvite* FindInvite(const FDAGuildId& Guild, const FDAPlayerKey& Invitee) const;

	/** Name rules: length, letters/digits/space/apostrophe/hyphen, no leading, trailing or double spaces. */
	static bool IsValidName(const FString& Name, const FDAGuildRules& Rules);
	/** Tag rules: length, letters and digits only. Compared case-insensitively. */
	static bool IsValidTag(const FString& Tag, const FDAGuildRules& Rules);

	// ---- Changes ----

	/** Founds a guild with Founder as leader. Treasury starts empty. */
	EDAGuildResult CreateGuild(const FDAPlayerKey& Founder, const FString& Name, const FString& Tag, int64 Now, const FDAGuildRules& Rules,
		FDAGuildId* OutId = nullptr);

	/** Inviter (InviteRank or above) invites Invitee, who must be in no guild. Re-inviting refreshes the expiry. */
	EDAGuildResult Invite(const FDAPlayerKey& Inviter, const FDAPlayerKey& Invitee, int64 Now, const FDAGuildRules& Rules);

	/** Invitee joins Guild as a Recruit, using an open invite. All of the invitee's other invites are dropped. */
	EDAGuildResult AcceptInvite(const FDAPlayerKey& Invitee, const FDAGuildId& Guild, int64 Now, const FDAGuildRules& Rules);

	/** Invitee turns the invite down. */
	EDAGuildResult DeclineInvite(const FDAPlayerKey& Invitee, const FDAGuildId& Guild);

	/**
	 * Player leaves. A leader can leave only as the last member (which disbands the guild, unless siege locked or the
	 * treasury still holds coin); otherwise they must hand over first. Starts the join cooldown.
	 */
	EDAGuildResult Leave(const FDAPlayerKey& Player, int64 Now, const FDAGuildRules& Rules, FDAGuildId* OutDisbanded = nullptr);

	/** Actor (KickRank or above) removes Target, who must rank strictly lower. Starts Target's join cooldown. */
	EDAGuildResult Kick(const FDAPlayerKey& Actor, const FDAPlayerKey& Target, int64 Now, const FDAGuildRules& Rules);

	/**
	 * Actor (SetRankRank or above) sets Target's rank. Target must rank below Actor, and the new rank must be below
	 * Actor's too: nobody makes a peer or a superior. Leader is never set this way (use TransferLeadership).
	 */
	EDAGuildResult SetRank(const FDAPlayerKey& Actor, const FDAPlayerKey& Target, EDAGuildRank NewRank, const FDAGuildRules& Rules);

	/** The leader hands leadership to another member and becomes an Officer. */
	EDAGuildResult TransferLeadership(const FDAPlayerKey& Leader, const FDAPlayerKey& NewLeader);

	/**
	 * The leader disbands the guild. Refused while siege locked, and while the treasury holds coin (TreasuryNotEmpty:
	 * withdraw it first, so coin never disappears with a guild). Every member gets the join cooldown.
	 */
	EDAGuildResult Disband(const FDAPlayerKey& Leader, int64 Now, const FDAGuildRules& Rules, FDAGuildId* OutDisbanded = nullptr);

	/** Coins arrive in the treasury (already taken from a player through the coin bank, or an admin grant). */
	EDAGuildResult AddToTreasury(const FDAGuildId& Guild, int64 Amount);

	/** Takes Amount out of the treasury (claims, upkeep, declarations, withdrawals). All or nothing. */
	EDAGuildResult TakeFromTreasury(const FDAGuildId& Guild, int64 Amount);

	/** Checks a withdrawal by Player before any coin moves: rank and balance. */
	EDAGuildResult CanWithdraw(const FDAPlayerKey& Player, int64 Amount, const FDAGuildRules& Rules, FDAGuildId& OutGuild) const;

	/** Drops expired invites and finished cooldowns. */
	void Expire(int64 Now);

private:
	void RemoveMember(FDAGuild& Guild, const FDAPlayerKey& Player, int64 Now, const FDAGuildRules& Rules);
	void RemoveGuild(const FDAGuildId& Id, int64 Now, const FDAGuildRules& Rules);
	bool IsOnJoinCooldown(const FDAPlayerKey& Player, int64 Now) const;
};
