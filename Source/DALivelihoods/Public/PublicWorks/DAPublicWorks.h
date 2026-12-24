// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "PublicWorks/DAPublicWorksSabotage.h"
#include "PublicWorks/DAPublicWorksTypes.h"
#include "Templates/Function.h"
#include "World/DAWeather.h"
#include "World/DAWorldTime.h"

class FDAItemCatalog;
class FDANpcSimulation;

/** What one pass of the public works ledger needs from the world. Everything but Rules and NowWorldHours is optional. */
struct DALIVELIHOODS_API FDAPublicWorksStepContext
{
	FDAPublicWorksStepContext(const FDAPublicWorksRules& InRules, double InNowWorldHours, EDASeason InSeason)
		: Rules(InRules), NowWorldHours(InNowWorldHours), Season(InSeason)
	{
	}

	const FDAPublicWorksRules& Rules;
	double NowWorldHours = 0.0;
	EDASeason Season = EDASeason::Spring;

	/** Weather in a region now, for flood odds. Unset = clear everywhere. */
	TFunction<EDAWeatherState(FName /*Region*/)> WeatherOf;

	/** The NPC simulation, for village funding, the mill's conversion and the fouled-well drain. Null = skip those. */
	FDANpcSimulation* Npcs = nullptr;

	/** Needed for the mill's conversion (stack sizes, weights). Null = no conversion. */
	const FDAItemCatalog* Catalog = nullptr;
};

/**
 * Every public work in one world, as plain data with pure rules: no world, no actors, so it is tested directly.
 *
 * Repair rounds: a work opens a round once Rules.MinRepairPercent of its integrity is missing. Each line of the round
 * asks for the missing share of the work's repair bill (rounded up, at least 1). Anyone gives toward a line until it
 * is covered; extra is never taken. When every line and the coin are covered, the work is restored to 100 and what
 * was given is used up (it leaves the economy: a sink). A broken work only comes back that way.
 *
 * Conservation: everything that came in is either still pledged to an open round or was used up by a finished one
 * (see GetTotals and CheckConservation). Callers take items and coin from a player only after asking how much is
 * still needed, and pass the exact amount they took.
 */
class DALIVELIHOODS_API FDAPublicWorks
{
public:
	/**
	 * Adds a work or updates a known one's definition. A known work keeps its saved state; an open round's lines are
	 * brought in line with the new bill without losing anything already given. False (and nothing changes) when the
	 * definition does not validate.
	 */
	bool RegisterWork(const FDAPublicWorkDefinitionData& Definition, const FDAPublicWorksRules& Rules, FString* OutError = nullptr);

	/**
	 * Applies saved states (from DAPublicWorksPersistence). Replaces any state with the same ID; a saved work with no
	 * definition yet is kept as it is and written back, and picks up its definition when one registers. Totals
	 * come from the save too; states registered before the load that the save does not hold are added to them.
	 */
	void RestoreSaved(TArray<FDAPublicWorkState>&& SavedStates, const FDAPublicWorksTotals& SavedTotals, const FDAPublicWorksRules& Rules);

	int64 GetLastRegionDay() const { return LastRegionDay; }
	void SetLastRegionDay(int64 Day) { LastRegionDay = Day; }

	const FDAPublicWorkState* FindState(FName WorkId) const { return States.Find(WorkId); }
	const FDAPublicWorkDefinitionData* FindDefinition(FName WorkId) const { return Definitions.Find(WorkId); }

	/** Every state, saved or registered, sorted by ID (deterministic saves). */
	TArray<FDAPublicWorkState> GetSortedStates() const;
	TArray<FName> GetSortedWorkIds() const;

	static EDAPublicWorkCondition ConditionOf(const FDAPublicWorkState& State, const FDAPublicWorksRules& Rules);
	EDAPublicWorkCondition GetCondition(FName WorkId, const FDAPublicWorksRules& Rules) const;

	/** 1 working, Rules.DamagedEffectScale damaged, 0 broken, repairing or unknown; times the work's overlay (jam, poison). */
	float GetEffectStrength(FName WorkId, const FDAPublicWorksRules& Rules) const;

	/** Units of ItemId the open round still needs. 0 when no round, not on the bill, or covered. */
	int32 GetItemsNeeded(FName WorkId, FName ItemId) const;
	int64 GetCoinsNeeded(FName WorkId) const;

	/**
	 * Gives up to Count units of ItemId toward the open round. OutAccepted is how many were taken (never more than the
	 * line still needed): the caller must have removed exactly that many from the giver, or must remove them now and
	 * call nothing else first. Ok only if at least one unit was taken.
	 */
	EDAPublicWorksResult ContributeItems(FName WorkId, const FDAPublicWorkDonor& Donor, FName ItemId, int32 Count, double NowWorldHours,
		const FDAPublicWorksRules& Rules, int32& OutAccepted, TArray<FDAPublicWorkEvent>* OutEvents = nullptr, bool bFromVillage = false);

	/**
	 * Carries off up to MaxCount of ItemId (None = coin) already pledged to the open round: a theft. OutTaken is how
	 * many came out; the caller must put exactly that many into the thief's bags or purse, or give them back with
	 * ContributeItems/ContributeCoins. The line asks again for what was taken. Ok only if at least one came out.
	 */
	EDAPublicWorksResult TakeFromRound(FName WorkId, FName ItemId, int64 MaxCount, double NowWorldHours, const FDAPublicWorksRules& Rules, int64& OutTaken,
		TArray<FDAPublicWorkEvent>* OutEvents = nullptr);

	/** Puts back Count that TakeFromRound took, when the thief's bags or purse refused them after all. */
	void UndoTake(FName WorkId, FName ItemId, int64 Count);

	/** Units of ItemId (None = coin) pledged to the open round now. */
	int64 GetPledged(FName WorkId, FName ItemId) const;

	/** Same, for coin. */
	EDAPublicWorksResult ContributeCoins(FName WorkId, const FDAPublicWorkDonor& Donor, int64 Coins, double NowWorldHours,
		const FDAPublicWorksRules& Rules, int64& OutAccepted, TArray<FDAPublicWorkEvent>* OutEvents = nullptr, bool bFromVillage = false);

	/** Takes Percent integrity off a work (raid, siege, admin). False for an unknown work or a non-positive amount. */
	bool ApplyDamage(FName WorkId, float Percent, EDAPublicWorkDamageCause Cause, double NowWorldHours, const FDAPublicWorksRules& Rules,
		TArray<FDAPublicWorkEvent>* OutEvents = nullptr);

	/** Damages every work standing in TerritoryId. Returns how many were hit. */
	int32 DamageTerritory(FName TerritoryId, float Percent, EDAPublicWorkDamageCause Cause, double NowWorldHours, const FDAPublicWorksRules& Rules,
		TArray<FDAPublicWorkEvent>* OutEvents = nullptr);

	/** Admin and tests: sets integrity directly (0-100). Rounds stay as they are; finishing one still restores to 100. */
	bool AdminSetIntegrity(FName WorkId, float Integrity, double NowWorldHours, const FDAPublicWorksRules& Rules, TArray<FDAPublicWorkEvent>* OutEvents = nullptr);

	/**
	 * Advances to Context.NowWorldHours: for every whole world day since a work was last rolled (at most
	 * Rules.MaxCatchUpWorldDays), wear, a seeded flood roll, the villagers' share toward an open round, and the work's
	 * conversion. Then the fouled-water drain for each region with a broken well. The first pass that sees a work only
	 * marks the day.
	 */
	void Step(const FDAPublicWorksStepContext& Context, TArray<FDAPublicWorkEvent>* OutEvents = nullptr);

	// ---- Sabotage overlay ----

	/** What sabotage does to a work now (effect, harm and funding scales). A neutral overlay clears it. Not saved: the sabotage ledger sets it. */
	void SetOverlay(FName WorkId, const FDAPublicWorkOverlay& Overlay);
	FDAPublicWorkOverlay GetOverlay(FName WorkId) const;

	// ---- Effects ----

	/** Product of every standing work's price effect for ItemId in Region, at its strength. 1 = no change. */
	float GetPriceMultiplier(FName Region, FName ItemId, const FDAPublicWorksRules& Rules) const;

	/** A bridge or ford can be crossed. Unknown works and other kinds always count as open. */
	bool IsCrossingOpen(FName WorkId, const FDAPublicWorksRules& Rules) const;

	/** Region has at least one well and none of them is standing. */
	bool IsWaterFouled(FName Region, const FDAPublicWorksRules& Rules) const;

	/** A standing salt trench in Region holds the Rootrot back there. */
	bool IsRootrotHeldBack(FName Region, const FDAPublicWorksRules& Rules) const;

	// ---- Conservation ----

	const FDAPublicWorksTotals& GetTotals() const { return Totals; }

	/** True when coin and units in == still pledged + used up + carried off, and every line has pledged <= needed. */
	bool CheckConservation(FString& OutError) const;

private:
	struct FRegionNpc
	{
		int64 Id = 0;
		int64 Coins = 0;
	};

	FDAPublicWorkState& FindOrAddState(const FDAPublicWorkDefinitionData& Definition);

	/** Opens a round, or grows its lines, to match the integrity now missing. */
	void UpdateRound(FDAPublicWorkState& State, const FDAPublicWorkDefinitionData& Definition, const FDAPublicWorksRules& Rules,
		TArray<FDAPublicWorkEvent>* OutEvents) const;

	/** Restores the work when every line and the coin are covered. */
	void CompleteIfCovered(FDAPublicWorkState& State, const FDAPublicWorksRules& Rules, TArray<FDAPublicWorkEvent>* OutEvents);

	void LoseIntegrity(FDAPublicWorkState& State, float Percent, EDAPublicWorkDamageCause Cause, double NowWorldHours, const FDAPublicWorksRules& Rules,
		TArray<FDAPublicWorkEvent>* OutEvents);

	void CreditDonor(FDAPublicWorkState& State, const FDAPublicWorkDonor& Donor, double Points, int64 Coins, int64 Units, const FDAPublicWorksRules& Rules) const;

	/** Share of a full repair one unit (or coin) of a line is worth, in points out of 100. */
	static double PointsPerUnit(const FDAPublicWorkState& State, int64 LineNeeded);

	void RollDay(FDAPublicWorkState& State, const FDAPublicWorkDefinitionData& Definition, int64 Day, const FDAPublicWorksStepContext& Context,
		TArray<FDAPublicWorkEvent>* OutEvents);

	void VillageFunding(FDAPublicWorkState& State, const FDAPublicWorkDefinitionData& Definition, const FDAPublicWorksStepContext& Context,
		TArray<FDAPublicWorkEvent>* OutEvents);

	void RunConversion(const FDAPublicWorkState& State, const FDAPublicWorkDefinitionData& Definition, const FDAPublicWorksStepContext& Context,
		TArray<FDAPublicWorkEvent>* OutEvents) const;

	static void EmitConditionChange(FName WorkId, EDAPublicWorkCondition Before, EDAPublicWorkCondition After, TArray<FDAPublicWorkEvent>* OutEvents);

	static TArray<FRegionNpc> LivingNpcsIn(const FDANpcSimulation& Npcs, FName Region);

	TMap<FName, FDAPublicWorkDefinitionData> Definitions;
	TMap<FName, FDAPublicWorkState> States;
	TMap<FName, FDAPublicWorkOverlay> Overlays;
	FDAPublicWorksTotals Totals;
	/** Last world day the region-wide fouled-water drain ran for. -1 = not yet. */
	int64 LastRegionDay = -1;
};
