// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DABountyBoard.h"
#include "Infamy/DAInfamyTypes.h"
#include "Templates/Function.h"

/** Answers "are these two players the same person or on the same side?" (alts, guildmates). May be empty. */
using FDAPlayerAssociationQuery = TFunction<bool(const FDAPlayerKey& A, const FDAPlayerKey& B)>;

/** Whether anyone the law listens to saw a kill, as the witness check answered. */
enum class EDAKillWitnessing : uint8
{
	/** Nobody checked (no witness source, or it isn't running): the kill counts as seen, as it always did. */
	NotChecked,
	/** Enough people saw it: the law knows now. */
	Witnessed,
	/** Not enough people saw it. Its infamy waits as a pending crime until someone reports it. */
	Unwitnessed,
};

/** How word of a pending crime reached the law. Each source gives its own share of the crime's infamy. */
enum class EDACrimeReportSource : uint8
{
	/** Enough people saw it at the time (full infamy). */
	Witnessed,
	/** Gossip spread it until enough NPCs of the region believed it (full infamy). */
	Rumour,
	/** The victim, or someone on their side, reported it in a town (VictimReportShare). */
	Victim,
	/** Someone else found the remains (DiscoveryReportShare). */
	Discovered,
};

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

	/** Whose land and whether it was in a town (and on market day). Defaults: no one's land, not a town. */
	FDALawContext Law;

	/** Whether anyone saw it. A kill in a town always counts as seen. */
	EDAKillWitnessing Witnessing = EDAKillWitnessing::NotChecked;

	/** Handles from the witness source (the NPC simulation's fact and killer person), kept so rumour can be checked later. */
	int64 WitnessFactId = 0;
	int64 KillerPersonId = 0;
};

/**
 * A kill that earned infamy nobody has reported yet. Its infamy is held back until the law hears of it, and is
 * forgotten when it expires. Server only, plain data, saved with the ledger.
 */
struct DAGAMEPLAY_API FDAPendingCrime
{
	int64 CrimeId = 0;
	FDAPlayerKey Killer;
	FDAPlayerKey Victim;
	/** Infamy the kill earned, judged when it happened (victim's tier, zone, town, season). A report gives a share of it. */
	float Infamy = 0.f;
	FDALawContext Law;
	/** Server clock seconds. */
	double CommittedAt = 0.0;
	/** Server clock seconds after which it can no longer be reported. 0 = never. */
	double ExpiresAt = 0.0;
	/** Opaque handles from the witness source; 0 when it has none. */
	int64 WitnessFactId = 0;
	int64 KillerPersonId = 0;
	/** What kind of crime it was. Kills are Murder; saves from before kinds were kept read as Murder too (only kills were crimes). */
	EDACrimeKind Kind = EDACrimeKind::Murder;
};

/**
 * A crime that isn't a kill (a theft, an assault, trespass), as the server saw it. Systems that detect crimes (loot,
 * stalls, gates, NPC homes) build it on the server; nothing a client sends becomes one. Offender is "Killer" in the
 * pending-crime and report types, which predate other crimes.
 */
struct DAGAMEPLAY_API FDACrimeReport
{
	FDAPlayerKey Offender;
	/** The player wronged; empty when it was an NPC or no one in particular (a shop, a shut gate). */
	FDAPlayerKey Victim;
	EDACrimeKind Kind = EDACrimeKind::Theft;
	/** How big: 1 is ordinary (a purse, a punch). Capped by the kind's MaxMagnitude. */
	float Magnitude = 1.f;
	FDALawContext Law;
	EDAKillWitnessing Witnessing = EDAKillWitnessing::NotChecked;
	/** Server clock seconds. */
	double Time = 0.0;
	int64 WitnessFactId = 0;
	int64 OffenderPersonId = 0;
};

/** What one non-kill crime changed. */
struct DAGAMEPLAY_API FDACrimeResolution
{
	float InfamyGained = 0.f;
	EDAInfamyTier OffenderTierBefore = EDAInfamyTier::Clean;
	EDAInfamyTier OffenderTierAfter = EDAInfamyTier::Clean;
	int64 PostedOrRaisedBountyId = 0;
	/** When nobody saw it: the pending crime holding its infamy (InfamyGained is 0 then). 0 otherwise. */
	int64 PendingCrimeId = 0;
	float PendingInfamy = 0.f;
};

/** A sentence being served: when its time is up, InfamyToClear of the infamy earned in Land is cleared. */
struct DAGAMEPLAY_API FDASentence
{
	FDAPlayerKey Player;
	/** The faction land whose infamy it clears. */
	FName Land;
	EDASentenceKind Kind = EDASentenceKind::Jail;
	/** The land's share of infamy when the sentence began. Crimes after that are not covered. */
	float InfamyToClear = 0.f;
	/** Seconds still to serve (online, and in place for jail and prison). */
	float SecondsLeft = 0.f;
	/** What it is for: the worst crime behind the infamy it clears. Unknown for sentences from older saves. */
	EDACrimeKind Crime = EDACrimeKind::Unknown;
	/** The full time it was given, for the activity cap and the history. */
	float OriginalSeconds = 0.f;
	/** Seconds taken off by activities so far (never more than MaxActivityReductionShare of OriginalSeconds). */
	float SecondsCutByActivities = 0.f;
	/** What the prisoner is doing now (an FDASentenceActivity ID); None = sitting it out. */
	FName ActivityId;
	/** Underworld standing earned during this sentence; added to the history when it is served. */
	float UnderworldEarned = 0.f;
	/** The placed jail or prison holding them (ADAPrisonSite); None = a town of the land. */
	FName SiteId;
	/** How watchful the guards are after recent escape tries; halves every Escape.AlertnessHalfLifeSeconds online. */
	float GuardAlertness = 0.f;
	/** Unbroken online seconds at the current activity (for fatigue); back to 0 when the activity changes. */
	float SecondsAtActivity = 0.f;
	/** How much of a winning streak the tables remember; halves every Gambling.StreakHalfLifeSeconds online. */
	float WinStreak = 0.f;

	bool IsLockedUp() const { return Kind == EDASentenceKind::Jail || Kind == EDASentenceKind::Prison; }
};

/** One stack in a locker. */
struct DAGAMEPLAY_API FDALockedItem
{
	FName ItemId;
	int32 Count = 0;
};

/** A prisoner's gear in the keepers' hands. Items moved here left the player's bags; nothing is ever made here. */
struct DAGAMEPLAY_API FDAGearLocker
{
	FDAPlayerKey Player;
	FName Land;
	FName SiteId;
	/** The gear policy it was taken under (FDAGearRules::Policies). */
	FName Policy;
	TArray<FDALockedItem> Items;
	/** World time it was taken, and when the sentence ended (0 while still serving). */
	double TakenAt = 0.0;
	double ReleasedAt = 0.0;
	/** What the keepers ask to hand it back, set at release. */
	int64 Fee = 0;

	int32 NumStacks() const { return Items.Num(); }
};

/** What one escape attempt changed. */
struct DAGAMEPLAY_API FDAEscapeOutcome
{
	EDAEscapeResult Result = EDAEscapeResult::NotServing;
	/** The sentence as it stood (for where and what it was for). */
	FDASentence Sentence;
	/** The contest as judged (odds, and what it cost or earned). */
	FDAEscapeResolution Resolution;
	/** Caught: seconds added. */
	float SecondsAdded = 0.f;
};

/** What reporting one pending crime changed. */
struct DAGAMEPLAY_API FDACrimeReportResult
{
	int64 CrimeId = 0;
	FDAPlayerKey Killer;
	FDAPlayerKey Victim;
	EDACrimeReportSource Source = EDACrimeReportSource::Witnessed;
	/** What kind of crime was reported, and where it happened. */
	EDACrimeKind Kind = EDACrimeKind::Murder;
	/** Whose land it happened on. */
	FDALawContext Law;
	float InfamyGained = 0.f;
	EDAInfamyTier KillerTierBefore = EDAInfamyTier::Clean;
	EDAInfamyTier KillerTierAfter = EDAInfamyTier::Clean;
	/** The killer's automatic bounty when this report posted or raised it; 0 otherwise. */
	int64 PostedOrRaisedBountyId = 0;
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

	/** When nobody saw the kill: the pending crime holding its infamy (InfamyGained is 0 then). 0 otherwise. */
	int64 PendingCrimeId = 0;
	float PendingInfamy = 0.f;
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
		/** Set when the fight started where hurting someone is a crime: if it goes quiet without a kill, it was assault. */
		bool bAssaultIfNoKill = false;
		/** Where the first hit landed, for that assault. */
		FDALawContext Law;
		FVector Location = FVector::ZeroVector;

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
	/** Sentences being served, at most one per player. */
	TArray<FDASentence> Sentences;
	/** Kills nobody has reported yet, oldest first. */
	TArray<FDAPendingCrime> PendingCrimes;

	/** What the law remembers of each player's crimes, kept after their infamy is gone (NPC reactions, quests, arcs). */
	TMap<FDAPlayerKey, FDACriminalHistory> Histories;

	/** Gear held for prisoners and released prisoners who haven't claimed it. */
	TMap<FDAPlayerKey, FDAGearLocker> Lockers;
	int64 NextCrimeId = 1;

	// ---- Pure rules ----

	/** (killer - victim) / max(victim, floor). 0 without power data or with non-finite input. */
	static float GetRelativeGap(const FDAInfamyRules& Rules, const FDAKillReport& Report);

	/**
	 * Infamy one kill gives the killer. Zero when the victim was already Wanted or worse (hunting outlaws is never a
	 * crime), when killer and victim are associated, or for a suicide. Otherwise the weaker-victim gain (only past
	 * both gap minimums, scaled by gap, zone and season) plus the zone's flat per-kill infamy. Inside a town the town's
	 * flat infamy is added and the total scaled by the town (or market-day) multiplier.
	 */
	static float ComputeKillInfamy(const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season, const FDAKillReport& Report,
		EDAInfamyTier VictimTier, bool bAssociated);

	/** Share of a pending crime's infamy that a report from Source gives, 0..1. */
	static float GetReportShare(const FDAInfamyRules& Rules, EDACrimeReportSource Source);

	/** How the faction holding Jurisdiction lets outlaws settle up. None land (no faction) has no path. */
	static EDARedemptionPath GetRedemptionPath(const FDAInfamyRules& Rules, FName Jurisdiction);

	/** Coins a Fine or BloodPrice costs to clear Infamy points, rounded up. 0 for other paths. */
	static int64 QuoteRedemptionCoins(const FDAInfamyRules& Rules, EDARedemptionPath Path, float Infamy);

	/** Most infamy Coins can clear on Path (whole coins only buy what they cover). 0 for other paths. */
	static float InfamyCoveredBy(const FDAInfamyRules& Rules, EDARedemptionPath Path, int64 Coins);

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

	const FDAPendingCrime* FindPendingCrime(int64 CrimeId) const;

	/**
	 * Pending crimes Reporter could report in a town of ReporterRegion: crimes against Reporter or someone associated with
	 * them, never one Reporter committed or one whose killer is on Reporter's side. A crime in no one's land (Region None)
	 * can be reported in any town; otherwise only in a town of its own region (bAnyRegion lifts that, for a server with no
	 * towns). IDs, oldest first.
	 */
	TArray<int64> FindCrimesReportableBy(const FDAPlayerKey& Reporter, FName ReporterRegion, bool bAnyRegion,
		const FDAPlayerAssociationQuery& Association) const;

	/** Pending crimes against Victim that Finder's finding the remains would report: not Victim, not the killer or their side. */
	TArray<int64> FindCrimesDiscoverableBy(const FDAPlayerKey& Finder, const FDAPlayerKey& Victim, const FDAPlayerAssociationQuery& Association) const;

	/**
	 * Whether starting a fight here is assault if nobody dies: assault is on, the defender isn't an outlaw (Wanted or
	 * worse; hunting outlaws is never a crime), and it is in a town or outside the wilds (or the wilds count too).
	 */
	static bool IsAssaultHere(const FDAInfamyRules& Rules, const FDALawContext& Law, EDAZoneRiskTier Zone, EDAInfamyTier DefenderTier);

	/**
	 * Seconds a sentence of Kind lasts for Infamy points, for crimes no worse than Crime: jail and hindered are capped by
	 * MaxSentenceSeconds; prison uses the justice rules' rate, minimum and cap. Locked-up time is scaled by the crime's
	 * SentenceMultiplier (the Unknown entry's, which is 1 by default, when Crime is Unknown).
	 */
	static float GetSentenceSeconds(const FDAInfamyRules& Rules, EDASentenceKind Kind, float Infamy, EDACrimeKind Crime = EDACrimeKind::Unknown);

	/** Jail or prison, for a locked-up sentence clearing Infamy points whose worst crime is Worst. */
	static EDASentenceKind ChooseConfinement(const FDAInfamyRules& Rules, EDACrimeKind Worst, float Infamy);

	/** Infamy one non-kill crime gives: the kind's BaseInfamy times magnitude, scaled by town (or market day) and season. */
	static float ComputeCrimeInfamy(const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season, const FDACrimeReport& Report);

	/** The worst crime behind Player's infamy from Land; Unknown when none is owed. */
	EDACrimeKind GetWorstCrimeInLand(const FDAPlayerKey& Player, FName Land) const;

	/** What the law remembers of Player's crimes; null when nothing. */
	const FDACriminalHistory* FindHistory(const FDAPlayerKey& Player) const { return Histories.Find(Player); }

	const FDASentence* FindSentence(const FDAPlayerKey& Player) const;

	/** True when Player's tier is at or past LockoutTier and Jurisdiction is one of the LockoutFactions (gates closed). */
	bool IsLockedOut(const FDAPlayerKey& Player, FName Jurisdiction, const FDAInfamyRules& Rules) const;

	/** Kills of Victim by Killer inside the repeat-kill window ending at Now. */
	int32 CountRecentKills(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, double Now, const FDAInfamyRules& Rules) const;

	// ---- Changes ----

	/**
	 * Attacker landed a hostile hit on Defender (server-side damage, shield hits included). Starts a fight with
	 * Attacker as the aggressor when the two have no live fight; otherwise only keeps the fight alive, so hitting back
	 * never makes the defender the aggressor. Returns true when this hit started a new fight.
	 */
	bool NoteHostileHit(const FDAPlayerKey& Attacker, const FDAPlayerKey& Defender, double Now, const FDAInfamyRules& Rules);

	/** The live fight Attacker just started with Defender is assault if it ends without a kill (see IsAssaultHere). */
	void MarkFightAsAssault(const FDAPlayerKey& Attacker, const FDAPlayerKey& Defender, const FDALawContext& Law, const FVector& Location);

	/**
	 * A player killed another: claims eligible bounties on the victim (and cuts the victim's infamy), then gives the
	 * killer infamy and posts or raises their automatic bounty when they crossed a tier. No infamy when the victim
	 * started a live fight with the killer (self-defence). When nobody saw it (Witnessing Unwitnessed, outside a town,
	 * bRequireWitnesses on), the infamy is held as a pending crime instead and given only when reported. The kill ends the fight between the two. A report with no
	 * killer, or the victim as killer, changes nothing and claims nothing.
	 */
	FDAKillResolution ResolveKill(const FDAKillReport& Report, const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season,
		const FDAPlayerAssociationQuery& Association);

	/**
	 * Word of a pending crime reached the law through Source: the killer gets the source's share of its infamy (posting
	 * or raising their automatic bounty as usual) and the crime is removed. False, changing nothing, for an unknown ID.
	 */
	bool ReportCrime(int64 CrimeId, EDACrimeReportSource Source, double Now, const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season,
		FDACrimeReportResult& OutResult);

	/**
	 * A crime that isn't a kill: the offender gets ComputeCrimeInfamy in the crime's land (posting or raising their
	 * automatic bounty as usual), or, when nobody saw it out where nobody lives, a pending crime of that kind waits for a
	 * report exactly like an unseen kill. Nothing for an empty offender, a crime against oneself, or a crime against
	 * someone associated with the offender.
	 */
	FDACrimeResolution ResolveCrime(const FDACrimeReport& Report, const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season,
		const FDAPlayerAssociationQuery& Association);

	/**
	 * Player settled Amount of the infamy they earned in Land (a fine, blood-price or penance with that land's faction).
	 * Removes up to Amount, never more than their share from Land, withdraws the automatic bounty below the clear level
	 * and forgets the player at zero, as decay does. Returns the infamy removed.
	 */
	float ReduceInfamyInLand(const FDAPlayerKey& Player, FName Land, float Amount, const FDAInfamyRules& Rules);

	/** Infamy Player earned in Land that is still on their record. */
	float GetInfamyInLand(const FDAPlayerKey& Player, FName Land) const;

	/**
	 * Player begins a sentence for the infamy they earned in Land. Asking for Jail or Prison locks them up in whichever
	 * the crimes call for (ChooseConfinement); Hindered is refused (TooSeriousForHindered) for prison crimes unless the
	 * rules allow it. Refused too when they already serve one or have no infamy from Land. Success sets OutSeconds to the
	 * time to serve; FindSentence then tells which kind it became and what it is for.
	 */
	EDARedemptionResult StartSentence(const FDAPlayerKey& Player, FName Land, EDASentenceKind Kind, const FDAInfamyRules& Rules, float& OutSeconds);

	/**
	 * Player tries to break out. Context comes from the caller (method, skills, tools, body, the scene); the ledger
	 * adds what it keeps (time served, the guards' alertness, the record, underworld standing) and judges it with
	 * Roll in 0..1 (FDAPrisonLife::ResolveEscape). Only from a locked-up sentence. Escaped: the sentence ends with its
	 * infamy still owed, the history counts the escape and the standing it earns. Caught: more time, smoothly more for
	 * a botch. Aborted: the guards are a little warier. The caller records the crimes (an escape either way it was
	 * seen, assault for a violent one caught).
	 */
	FDAEscapeOutcome AttemptEscape(const FDAPlayerKey& Player, FDAEscapeContext Context, float Roll, const FDAInfamyRules& Rules);

	// ---- Designer options: sites, gear, arrest ----

	/** Which site holds Player's sentence (None = a town). False if they aren't serving. */
	bool SetSentenceSite(const FDAPlayerKey& Player, FName SiteId);

	/** Takes ShareOff (0..0.9) off a sentence just started, as for surrendering. */
	void DiscountSentence(const FDAPlayerKey& Player, float ShareOff);

	/** Puts Items in Player's locker (adding to any already held). */
	void StoreInLocker(const FDAPlayerKey& Player, FName Land, FName SiteId, FName Policy, TConstArrayView<FDALockedItem> Items, double Now);

	const FDAGearLocker* FindLocker(const FDAPlayerKey& Player) const { return Lockers.Find(Player); }

	/** Marks Player's locker released (the sentence ended) with the fee to claim it. */
	void ReleaseLocker(const FDAPlayerKey& Player, int64 Fee, double Now);

	/** Takes Player's locker out (to hand back). False if none. */
	bool TakeLocker(const FDAPlayerKey& Player, FDAGearLocker& Out);

	/** Lockers released longer ago than their policy waits; removed and handed out for the caller to dispose of. */
	void ExpireLockers(double Now, const FDAInfamyRules& Rules, TArray<FDAGearLocker>& OutUnclaimed);

	/** The terms on bounties for Target now: their land with the most infamy, its arrest policy and their worst crime there. */
	EDABountyTerms GetBountyTerms(const FDAPlayerKey& Target, const FDAInfamyRules& Rules) const;

	/**
	 * Hunter brought Target in alive: claims every bounty on Target whose terms allow a capture and that CheckClaim
	 * allows, with the land's alive bonus on minted rewards. Same anti-abuse checks as a kill.
	 */
	FDAKillResolution CaptureBounties(const FDAPlayerKey& Target, const FDAPlayerKey& Hunter, double Now, const FDAInfamyRules& Rules,
		const FDAPlayerAssociationQuery& Association);

	/** Fills the parts of an escape context the ledger keeps. False if Player isn't locked up. */
	bool FillEscapeContext(const FDAPlayerKey& Player, FDAEscapeContext& Context) const;

	/** Fills the parts of a wager context the ledger keeps (prison or jail, standing, streak). False if not locked up. */
	bool FillWagerContext(const FDAPlayerKey& Player, FDAWagerContext& Context) const;

	/** A wager was resolved during Player's sentence: standing (up or down) and the streak. */
	void NoteWager(const FDAPlayerKey& Player, const FDAWagerResolution& Resolution);

	/**
	 * A prisoner starts doing ActivityId (None stops). Only for a locked-up sentence, and only an activity offered where
	 * they are held (jail or prison). The time itself is applied by ServeSentence, so it counts only while online and in
	 * place.
	 */
	EDASentenceActivityResult SetSentenceActivity(const FDAPlayerKey& Player, FName ActivityId, const FDAInfamyRules& Rules);

	/**
	 * Seconds of online time passed for a player serving a sentence; bInPlace says whether they were where it must be
	 * served (in a town of its land, for jail and prison; hindered sentences count anywhere). In place, the current
	 * activity takes extra time off (up to the cap) and earns underworld standing. When the time is up the sentence ends,
	 * its infamy is cleared from its land and a locked-up sentence goes on the criminal history. Returns the infamy
	 * cleared (0 while it runs). OutEnded, when given, says whether it ended; OutServed receives the sentence as it ended.
	 * ActivityOutput scales the activity's listed rates for this stretch (FDAPrisonLife::LabourOutput; 1 = an average
	 * hand). The guards' alertness and the tables' memory of a streak fade with the same online time.
	 */
	float ServeSentence(const FDAPlayerKey& Player, float Seconds, bool bInPlace, const FDAInfamyRules& Rules, bool* OutEnded = nullptr,
		FDASentence* OutServed = nullptr, float ActivityOutput = 1.f);

	/**
	 * DecayingSeconds of time passed for Player (online time unless offline decay is on). Uses up the decay delay
	 * first, then decays. Withdraws the automatic bounty below the clear level and forgets the player at zero.
	 * Returns true when the player's tier or bounty state changed.
	 */
	bool AdvanceTime(const FDAPlayerKey& Player, float DecayingSeconds, const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season);

	/**
	 * The law forgives Player ForgivenShare (0..1) of their infamy. The automatic bounty goes when what is left is below
	 * the clear level. Bounties other players funded stay: that coin is theirs, not the law's. Returns the infamy forgiven.
	 */
	float Pardon(const FDAPlayerKey& Player, float ForgivenShare, const FDAInfamyRules& Rules);

	/** Checks a player-funded bounty before any coins move. */
	EDAPostBountyResult CanPostPlayerBounty(const FDAPlayerKey& Funder, const FDAPlayerKey& Target, int64 Coins, const FDAInfamyRules& Rules) const;

	/** Adds a player-funded bounty whose coins are already escrowed. Returns its ID, 0 when CanPostPlayerBounty fails. */
	int64 AddPlayerBounty(const FDAPlayerKey& Funder, const FDAPlayerKey& Target, int64 EscrowedCoins, double Now, const FDAInfamyRules& Rules);

	/**
	 * Removes expired player bounties (for refunds), forgets kills, claims and fights too old to matter, and drops
	 * pending crimes whose trail went cold (they never give infamy). OutColdCrimes, when given, receives those.
	 * OutAssaults, when given, receives fights marked as assault that went quiet without a kill (a kill ends its fight
	 * first, so it is murder instead, never both).
	 */
	void Expire(double Now, const FDAInfamyRules& Rules, TArray<FDABounty>& OutExpired, TArray<FDAPendingCrime>* OutColdCrimes = nullptr,
		TArray<FAggressionEntry>* OutAssaults = nullptr);

private:
	static bool AreAssociated(const FDAPlayerAssociationQuery& Association, const FDAPlayerKey& A, const FDAPlayerKey& B);
	void RecordKill(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, double Now);

	/** After a record's infamy went down: withdraw the automatic bounty below the clear level, reset the bounty tier, forget at zero. */
	void SettleAfterReduction(const FDAPlayerKey& Player, const FDAInfamyRules& Rules);

	/** Gives Killer Gain infamy now, earned in Land, and posts or raises their automatic bounty on a tier climb. Returns the infamy really added. */
	float ApplyInfamyGain(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, FName Land, EDACrimeKind Kind, float Gain, double Now,
		const FDAInfamyRules& Rules, const FDAPvPSeasonModifiers& Season, EDAInfamyTier& OutTierAfter, int64& OutBountyId);

	/** Holds Infamy from an unseen crime as a pending crime (dropping the oldest past MaxPendingCrimes). Returns its ID. */
	int64 AddPendingCrime(const FDAPlayerKey& Offender, const FDAPlayerKey& Victim, EDACrimeKind Kind, float Infamy, const FDALawContext& Law,
		double Now, int64 WitnessFactId, int64 OffenderPersonId, const FDAInfamyRules& Rules);
};
