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
	/**
	 * True when the kill happened inside a war both sides signed up for (a guild siege during its window, between
	 * members on opposite sides). Such a kill gives no infamy; bounties on the victim can still be claimed.
	 */
	bool bSanctionedWar = false;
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

	/** True when the victim started the fight with the killer, so the kill gave no infamy. */
	bool bSelfDefence = false;

	/** True when the kill was part of a sanctioned war (a siege), so it gave no infamy. */
	bool bSanctionedWar = false;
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

	/** One fight between two players, kept for self-defence: who landed the first hostile hit, and the latest hit. */
	struct FAggressionEntry
	{
		FDAPlayerKey Aggressor;
		FDAPlayerKey Defender;
		double StartedAt = 0.0;
		double LastHitAt = 0.0;

		bool IsBetween(const FDAPlayerKey& A, const FDAPlayerKey& B) const
		{
			return (Aggressor == A && Defender == B) || (Aggressor == B && Defender == A);
		}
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
	/** Live fights. Small: entries go when a fight goes quiet past AggressionExpirySeconds or ends in a kill. */
	TArray<FAggressionEntry> Aggressions;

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

	/** True when Aggressor started a fight with Against that is still live at Now (self-defence). */
	bool WasAggressor(const FDAPlayerKey& Aggressor, const FDAPlayerKey& Against, double Now, const FDAInfamyRules& Rules) const;

	/** The live fight between A and B at Now, in either order; null when none or it went quiet. */
	const FAggressionEntry* FindLiveFight(const FDAPlayerKey& A, const FDAPlayerKey& B, double Now, const FDAInfamyRules& Rules) const;

	/** Kills of Victim by Killer inside the repeat-kill window ending at Now. */
	int32 CountRecentKills(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, double Now, const FDAInfamyRules& Rules) const;

	// ---- Changes ----

	/**
	 * Attacker landed a hostile hit on Defender (server-side damage, shield hits included). Starts a fight with
	 * Attacker as the aggressor when the two have no live fight; otherwise only keeps the fight alive, so hitting back
	 * never makes the defender the aggressor. Returns true when this hit started a new fight.
	 */
	bool NoteHostileHit(const FDAPlayerKey& Attacker, const FDAPlayerKey& Defender, double Now, const FDAInfamyRules& Rules);

	/**
	 * A player killed another: claims eligible bounties on the victim (and cuts the victim's infamy), then gives the
	 * killer infamy and posts or raises their automatic bounty when they crossed a tier. No infamy when the victim
	 * started a live fight with the killer (self-defence). The kill ends the fight between the two. A report with no
	 * killer, or the victim as killer, changes nothing and claims nothing.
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

	/** Removes expired player bounties (for refunds) and forgets kills, claims and fights too old to matter. */
	void Expire(double Now, const FDAInfamyRules& Rules, TArray<FDABounty>& OutExpired);

private:
	static bool AreAssociated(const FDAPlayerAssociationQuery& Association, const FDAPlayerKey& A, const FDAPlayerKey& B);
	void RecordKill(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, double Now);
};
