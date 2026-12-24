// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Guilds/DAGuildRoster.h"
#include "Territory/DATerritoryTypes.h"

/**
 * Every territory and siege on a server, as plain data with pure rules: claims, upkeep, siege windows, declarations,
 * objective capture and who wins. No world or actor is touched; coins move only between guild treasuries in the
 * FDAGuildRoster passed in. UDAGuildSubsystem feeds it validated requests, the UTC time, and once a second the
 * eligible fighters it counted on each objective.
 *
 * Every change appends FDATerritoryEvents to OutEvents (when given) so the server can log, replicate and notify.
 */
struct DAGAMEPLAY_API FDATerritoryMap
{
	TMap<FName, FDATerritoryState> Territories;
	TMap<int64, FDASiege> Sieges;
	/** Failed sieges, for the redeclare cooldown: attacker, territory, when it ended. */
	struct FFailedSiege
	{
		FDAGuildId Attacker;
		FName TerritoryId;
		int64 EndedAt = 0;
	};
	TArray<FFailedSiege> FailedSieges;
	int64 NextSiegeId = 1;

	// ---- Time ----

	static constexpr int64 SecondsPerHour = 3600;
	static constexpr int64 SecondsPerWeek = 7 * 24 * 3600;

	/** UTC hour of the week, Monday 00:00 = 0. Unix time 0 was a Thursday. */
	static int32 HourOfWeek(int64 UnixSeconds);

	/** The first start of a window at WindowHourOfWeek that is at or after UnixSeconds. Daily windows use only its hour of the day. */
	static int64 NextWindowStart(int64 UnixSeconds, int32 WindowHourOfWeek, EDASiegeWindowCycle Cycle = EDASiegeWindowCycle::Weekly);

	// ---- Setup ----

	/** Adds a territory (unowned), or refreshes the definition of a known one and keeps its owner. False on a bad ID. */
	bool RegisterTerritory(const FDATerritoryDefinitionData& Definition);

	// ---- Queries ----

	const FDATerritoryState* FindTerritory(FName TerritoryId) const { return Territories.Find(TerritoryId); }
	const FDASiege* FindSiege(int64 SiegeId) const { return Sieges.Find(SiegeId); }
	FDAGuildId GetOwner(FName TerritoryId) const;
	int32 CountTerritoriesOf(const FDAGuildId& Guild) const;
	int32 CountOpenSiegesAttackedBy(const FDAGuildId& Guild) const;

	/** True while Guild attacks or defends a scheduled or running siege. The roster uses this to block disbanding. */
	bool IsSiegeLocked(const FDAGuildId& Guild) const;

	/** The running siege at a territory, or null. */
	const FDASiege* FindActiveSiegeAt(FName TerritoryId) const;

	/**
	 * Which side Player fights on in a siege: in the attacking or defending guild and a member since before it was
	 * declared. Anyone who joined later, or is in neither guild, is None and counts for nothing.
	 */
	EDASiegeSide GetSiegeSide(const FDASiege& Siege, const FDAPlayerKey& Player, const FDAGuildRoster& Roster) const;

	/**
	 * True when Killer and Victim are eligible fighters on opposite sides of a siege running at TerritoryId. Such a
	 * kill is sanctioned war: it gives no infamy.
	 */
	bool IsSanctionedKill(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, FName TerritoryId, const FDAGuildRoster& Roster) const;

	// ---- Owner actions ----

	/** Player claims an unowned territory for their guild, paying ClaimCost from its treasury. */
	EDATerritoryResult Claim(const FDAPlayerKey& Player, FName TerritoryId, int64 Now, FDAGuildRoster& Roster, const FDAGuildRules& GuildRules,
		const FDATerritoryRules& Rules, TArray<FDATerritoryEvent>* OutEvents = nullptr);

	/** Player gives up a territory their guild holds. Refused while a siege there is scheduled or running. */
	EDATerritoryResult Release(const FDAPlayerKey& Player, FName TerritoryId, int64 Now, const FDAGuildRoster& Roster,
		const FDAGuildRules& GuildRules, TArray<FDATerritoryEvent>* OutEvents = nullptr);

	/** Player moves the weekly siege window of a territory their guild holds. Sieges already scheduled keep their time. */
	EDATerritoryResult SetSiegeWindow(const FDAPlayerKey& Player, FName TerritoryId, int32 WindowHourOfWeek, int64 Now,
		const FDAGuildRoster& Roster, const FDAGuildRules& GuildRules, const FDATerritoryRules& Rules,
		TArray<FDATerritoryEvent>* OutEvents = nullptr);

	// ---- Sieges ----

	/** Checks a declaration without changing anything. */
	EDATerritoryResult CanDeclareSiege(const FDAPlayerKey& Player, FName TerritoryId, int64 Now, const FDAGuildRoster& Roster,
		const FDAGuildRules& GuildRules, const FDATerritoryRules& Rules) const;

	/**
	 * Player declares a siege on another guild's territory for their own guild, paying DeclarationCost from its
	 * treasury. It is scheduled for the territory's first window at least MinNoticeSeconds away.
	 */
	EDATerritoryResult DeclareSiege(const FDAPlayerKey& Player, FName TerritoryId, int64 Now, FDAGuildRoster& Roster,
		const FDAGuildRules& GuildRules, const FDATerritoryRules& Rules, int64* OutSiegeId = nullptr,
		TArray<FDATerritoryEvent>* OutEvents = nullptr);

	/**
	 * One step of a running siege. Presence has one entry per objective: the eligible attackers and defenders the
	 * server counted on it. Attackers alone push progress up, defenders alone push it down, both or neither hold it.
	 * The step is capped at MaxObjectiveStepSeconds. Attackers win once they hold every objective for
	 * HoldAllSecondsToWin in a row, unless bHoldingWins is off because the siege is about breaking a Keep.
	 */
	EDATerritoryResult StepSiege(int64 SiegeId, const TArray<FDASiegePresence>& Presence, float DeltaSeconds, int64 Now,
		FDAGuildRoster& Roster, const FDATerritoryRules& Rules, TArray<FDATerritoryEvent>* OutEvents = nullptr, bool bHoldingWins = true);

	/** The Keep of a territory fell: the attackers of the siege running there win it. Refused outside a running siege. */
	EDATerritoryResult BreakKeep(FName TerritoryId, int64 Now, FDAGuildRoster& Roster, const FDATerritoryRules& Rules,
		TArray<FDATerritoryEvent>* OutEvents = nullptr);

	/**
	 * The clock: starts sieges whose window opened, ends running sieges whose window closed (defenders win), charges
	 * upkeep, releases territories after too many missed payments, and cleans up after guilds that no longer exist.
	 * Safe to call as often as wanted.
	 */
	void Advance(int64 Now, FDAGuildRoster& Roster, const FDATerritoryRules& Rules, TArray<FDATerritoryEvent>* OutEvents = nullptr);

private:
	void ResolveSiege(FDASiege& Siege, EDASiegePhase Outcome, int64 Now, FDAGuildRoster& Roster, const FDATerritoryRules& Rules,
		TArray<FDATerritoryEvent>* OutEvents);
	void CancelSiege(FDASiege& Siege, bool bRefund, FDAGuildRoster& Roster, TArray<FDATerritoryEvent>* OutEvents);
	void ReleaseTerritory(FDATerritoryState& Territory, EDATerritoryEventType Why, TArray<FDATerritoryEvent>* OutEvents);
	static void Emit(TArray<FDATerritoryEvent>* OutEvents, EDATerritoryEventType Type, FName TerritoryId, const FDAGuildId& Guild,
		const FDAGuildId& OtherGuild = FDAGuildId(), int64 SiegeId = 0, int64 Coins = 0, int32 ObjectiveIndex = INDEX_NONE);
};
