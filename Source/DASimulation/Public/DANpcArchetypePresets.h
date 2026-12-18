// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class UDANpcArchetype;

/**
 * Working NPC archetypes defined in code, one per faction and role, so settlements can be seeded before any
 * DANpcArchetype asset exists. Real assets win: an asset with the same name replaces its preset.
 *
 * IDs: Archetype_<Faction>_<Role>, e.g. Archetype_EmberCrown_Smith. Factions: EmberCrown, Wyrdkin, GreyCloister,
 * SteppeHosts, FreeCompanies (the original five; display names Hearthcrown, Barrow Clans, Order of the Ashen Bell, Saltgrass
 * Hosts, Coinsworn Companies), Netwardens, IronholdClans, Rootwise, LastWard, Wellkeepers. Roles:
 *   Carpenter  saws logs into planks, fletches arrows          (needs logs, bone)
 *   Smith      smelts ore, forges weapons and tools            (needs iron ore)
 *   Tanner     tans hides, stitches jerkins                    (needs hides, sinew)
 *   Cook       roasts and salts meat                           (needs raw meat, salt)
 *   Soldier    no trade; fielded in war parties
 *   Labourer   no trade; the cheapest hand to hire
 * Everyone eats roast, salt or (if desperate) raw meat. Raw materials come from players: NPCs cannot hunt, fell or
 * mine, so their shortages become the job board's work orders.
 */
namespace DANpcArchetypePresets
{
	DASIMULATION_API TArray<FName> GetFactions();
	DASIMULATION_API TArray<FName> GetRoles();

	/** Archetype_<FactionShort>_<Role>. FactionId may be given with or without the "Faction_" prefix. */
	DASIMULATION_API FName MakeId(FName FactionId, FName Role);

	DASIMULATION_API TArray<FName> GetIds();

	/** A new transient archetype for a preset ID, or null if the ID is not a preset. */
	DASIMULATION_API UDANpcArchetype* Create(FName Id, UObject* Outer);

	/** The role part of a preset ID, None if it is not one. */
	DASIMULATION_API FName GetRole(FName ArchetypeId);
}
