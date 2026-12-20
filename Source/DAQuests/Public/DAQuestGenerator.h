// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAQuestRules.h"
#include "DAQuestTypes.h"

class FDAItemCatalog;
class FDANpcArchetypeSource;
class FDANpcSimulation;
class IDAQuestNpcPurse;

/** What the generator reads. Passed in, so it works the same in game and in tests. */
struct DAQUESTS_API FDAQuestGenInput
{
	FDAQuestGenInput(const FDANpcSimulation& InSim, const FDANpcArchetypeSource& InArchetypes, const FDAQuestRules& InRules)
		: Sim(InSim), Archetypes(InArchetypes), Rules(InRules)
	{
	}

	const FDANpcSimulation& Sim;
	const FDANpcArchetypeSource& Archetypes;
	const FDAQuestRules& Rules;

	/** The board to fill: NPCs whose home is in this region ask for quests. */
	FName Region;

	/** NPCs who already have an offer on a board or a quest in a log. Each NPC asks for one thing at a time. */
	TSet<FDANpcId> BusyGivers;

	/** Whose coin pays. An NPC who cannot afford a quest's reward does not offer it. Null means nobody can afford anything. */
	const IDAQuestNpcPurse* Purse = nullptr;

	/** How many more offers the board has room for. */
	int32 Room = 0;

	/** Recipes, for work orders (what a working NPC is missing). Null = no work orders. */
	const FDAItemCatalog* Catalog = nullptr;
};

/**
 * Turns what the living world actually needs into quests. Nothing is picked from a static list:
 *  - Hunger: a living NPC whose Hunger is low and who holds nothing they eat asks for food they eat (Deliver).
 *  - Safety: a living NPC whose Safety is low asks for the hostiles of the region to be culled (Hunt).
 *  - Grievance: a living NPC who saw, was hurt by or has heard of a robbery, assault or killing whose culprit is unknown
 *    (or not a player: players are the bounty system's business) asks for hostiles to be culled. How sure and how
 *    upset they are decides how pressing it is; how bad they remember it being decides how many kills.
 *  - Work: a living NPC with work recipes who cannot craft any of them for want of an input posts a supply order for
 *    the first missing input of their preferred recipe (Deliver), paid at their own price for it plus a premium.
 *  - Escort: a living NPC with a living relative whose home is in another region, MinEscortDistanceCm..MaxEscortDistanceCm
 *    away, asks to be walked there: for good (Refuge) when their Safety is below RefugeSafetyBelow, otherwise as a visit
 *    on a seeded daily roll (KinVisitChancePerDay). The nearest such relative is the destination.
 * A quest is offered only if the giver's own purse can pay the reward (see IDAQuestNpcPurse). Pure over the simulation's records: same world, same offers. Quest IDs are assigned by the caller.
 */
struct DAQUESTS_API FDAQuestGenerator
{
	/**
	 * Appends up to Input.Room new offers for Input.Region, most pressing first (ties by NPC ID). Status Offered, QuestId 0.
	 * Each NPC contributes at most one: their most pressing need.
	 */
	static void Generate(const FDAQuestGenInput& Input, TArray<FDAQuest>& OutOffers);
};
