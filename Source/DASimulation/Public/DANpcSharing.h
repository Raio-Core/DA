// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class FDAItemCatalog;
class FDANpcArchetypeSource;
class FDANpcSimulation;

/** What one sharing pass did. */
struct FDANpcShareStats
{
	/** Units handed from a neighbour to a hungry NPC. */
	int32 UnitsShared = 0;
	/** Hungry NPCs with no food who found nobody with any to spare. */
	int32 Unfed = 0;
};

/**
 * Neighbours sharing food, with no coin. Soldiers, smiths and carpenters earn nothing from other NPCs, so once their coin
 * is spent they would starve beside full stores; in a village the neighbours feed them instead.
 *
 * Rule, per pass: every living NPC that is hungry (Hunger under its archetype's ActBelow) and holds none of the food it
 * eats takes one unit from a living neighbour in the same home region, in ID order. A neighbour gives only food it holds
 * beyond its own stock (FoodStockSimHours of its own hunger), and the taker takes the first food on its own list that
 * the neighbour can spare. Items move between two packs through FDAInventory, all or nothing, so nothing is created or
 * destroyed. No randomness: same records, same result.
 *
 * Server only. Plain C++ over FDANpcSimulation, run once per server frame after the steps.
 */
struct DASIMULATION_API FDANpcSharing
{
	static FDANpcShareStats ShareFood(const FDAItemCatalog& Catalog, const FDANpcArchetypeSource& Archetypes, FDANpcSimulation& Npcs);
};
