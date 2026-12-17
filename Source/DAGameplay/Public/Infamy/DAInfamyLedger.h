// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DABountyBoard.h"
#include "Infamy/DAInfamyTypes.h"
#include "Templates/Function.h"

/** Answers "are these two players the same person or on the same side?" (alts, guildmates). May be empty. */
using FDAPlayerAssociationQuery = TFunction<bool(const FDAPlayerKey& A, const FDAPlayerKey& B)>;

/** One player death caused by another player, as the infamy rules see it. Built by the server from the death event. */
struct DAGAMEPLAY_API FDAKillReport
{
	FDAPlayerKey Killer;
	FDAPlayerKey Victim;
	EDAZoneRiskTier ZoneTier = EDAZoneRiskTier::Safe;
	/** False when no power rating is available; only flat zone infamy applies then. */
	bool bHasPowerGap = false;
	float KillerPower = 0.f;
	float VictimPower = 0.f;
	/** Server clock seconds. */
	double Time = 0.0;
};

/** A bounty a kill claimed. The server pays it out. */
struct DAGAMEPLAY_API FDABountyClaim
{
	FDABounty Bounty;
	FDAPlayerKey Hunter;
};

/** A bounty a kill did not claim, and why (for logs and anti-abuse review). */
struct DAGAMEPLAY_API FDABlockedClaim
{
	int64 BountyId = 0;
	EDABountyClaimBlock Reason = EDABountyClaimBlock::None;
};

/** Everything one kill changed. */
struct DAGAMEPLAY_API FDAKillResolution
{
	float InfamyGained = 0.f;
	EDAInfamyTier KillerTierBefore = EDAInfamyTier::Clean;
	EDAInfamyTier KillerTierAfter = EDAInfamyTier::Clean;
	EDAInfamyTier VictimTierBefore = EDAInfamyTier::Clean;
	EDAInfamyTier VictimTierAfter = EDAInfamyTier::Clean;

	TArray<FDABountyClaim> Claims;
	TArray<FDABlockedClaim> Blocked;

	/** Share of the victim's coins (basis points) the hunter takes too; set when an automatic bounty was claimed. */
	int32 TargetForfeitBasisPoints = 0;

	/** The killer's automatic bounty when this kill posted or raised it; 0 otherwise. */
	int64 PostedOrRaisedBountyId = 0;
};

/**
 * The whole infamy and bounty state of a server, as plain data with pure rules: per-player records, the bounty
 * board and short histories for anti-abuse. No world, actor or coin is touched here; UDAInfamySubsystem feeds it
 * deaths and time and carries out the coin movements it returns. Everything is keyed by FDAPlayerKey.
 */
struct DAGAMEPLAY_API FDAInfamyLedger
{
	/** One kill, kept for the repeat-kill rule. */
	struct FKillEntry
	{
		FDAPlayerKey Killer;
		FDAPlayerKey Victim;
		double Time = 0.0;
	};

	/** One claim, kept for the claim cooldown. */
	struct FClaimEntry
	{
		FDAPlayerKey Hunter;
		FDAPlayerKey Target;
		double Time = 0.0;
	};

	TMap<FDAPlayerKey, FDAInfamyRecord> Records;
	FDABountyBoard Board;
	TArray<FKillEntry> RecentKills;
	TArray<FClaimEntry> RecentClaims;

	// ---- Pure rules ----

	/** (killer - victim) / max(victim, floor). 0 without power data or with non-finite input. */
	static float GetRelativeGap(const FDAInfamyRules& Rules, const FDAKillReport& Report);

	/**
	 * Infamy one kill gives the killer. Zero when the victim was already Wanted or worse (hunting outlaws is never a
	 * crime), when killer and victim are associated, or for a suicide. Otherwise the weaker-victim gain (only past
	 * both gap minimums, scaled by gap, zone and season) plus the zone's flat per-kill infamy.
	 */
	static float ComputeKillInfamy(const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season, const FDAKillReport& Report,
		EDAInfamyTier VictimTier, bool bAssociated);

	/** Minted reward for an automatic bounty at Tier, scaled by the season and by the target's distinct victims. */
	static int64 ComputeSystemBountyReward(const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season, EDAInfamyTier Tier,
		int32 DistinctVictims);

	// ---- Queries ----

	const FDAInfamyRecord* FindRecord(const FDAPlayerKey& Player) const { return Records.Find(Player); }
	float GetInfamy(const FDAPlayerKey& Player) const;
	EDAInfamyTier GetTier(const FDAPlayerKey& Player, const FDAInfamyRules& Rules) const;

	/** Whether Hunter killing Bounty's target now would claim it. Call before RecordKill for the same kill. */
	EDABountyClaimBlock CheckClaim(const FDABounty& Bounty, const FDAPlayerKey& Hunter, double Now, const FDAInfamyRules& Rules,
		const FDAPlayerAssociationQuery& Association) const;

	/** Kills of Victim by Killer inside the repeat-kill window ending at Now. */
	int32 CountRecentKills(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, double Now, const FDAInfamyRules& Rules) const;

	// ---- Changes ----

	/**
	 * A player killed another: claims eligible bounties on the victim (and cuts the victim's infamy), then gives the
	 * killer infamy and posts or raises their automatic bounty when they crossed a tier. A report with no killer, or
	 * the victim as killer, changes nothing and claims nothing.
	 */
	FDAKillResolution ResolveKill(const FDAKillReport& Report, const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season,
		const FDAPlayerAssociationQuery& Association);

	/**
	 * DecayingSeconds of time passed for Player (online time unless offline decay is on). Uses up the decay delay
	 * first, then decays. Withdraws the automatic bounty below the clear level and forgets the player at zero.
	 * Returns true when the player's tier or bounty state changed.
	 */
	bool AdvanceTime(const FDAPlayerKey& Player, float DecayingSeconds, const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season);

	/** Checks a player-funded bounty before any coins move. */
	EDAPostBountyResult CanPostPlayerBounty(const FDAPlayerKey& Funder, const FDAPlayerKey& Target, int64 Coins, const FDAInfamyRules& Rules) const;

	/** Adds a player-funded bounty whose coins are already escrowed. Returns its ID, 0 when CanPostPlayerBounty fails. */
	int64 AddPlayerBounty(const FDAPlayerKey& Funder, const FDAPlayerKey& Target, int64 EscrowedCoins, double Now, const FDAInfamyRules& Rules);

	/** Removes expired player bounties (for refunds) and forgets kills and claims too old to matter. */
	void Expire(double Now, const FDAInfamyRules& Rules, TArray<FDABounty>& OutExpired);

private:
	static bool AreAssociated(const FDAPlayerAssociationQuery& Association, const FDAPlayerKey& A, const FDAPlayerKey& B);
	void RecordKill(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, double Now);
};
