// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class UDAEnemyDefinition;
class UDASpawnTable;

/**
 * A starter set of enemies, defined in code so the first level plays before any enemy asset exists. Real assets win: a
 * DAEnemy asset with the same name replaces its preset everywhere, so designers can take over any of them by creating
 * the asset in the editor. All numbers are first-pass tuning for the MVP slice, not balance.
 *
 *   Enemy_Wolf      fast, fragile, two short attacks (bite, lunge)
 *   Enemy_Bandit    the baseline humanoid, one cone swing
 *   Enemy_Skeleton  slow undead, one wide slash
 *   Enemy_Brute     tanky, heavy ground slam and a swing
 *   Boss_Warlord    three phases, four telegraphed attacks
 *
 * Wild animals (no coin; butcher the carcass for meat, hide, fur, bone, sinew, antler):
 *   Animal_Deer     skittish herds, outrun a man; the bow's quarry
 *   Animal_Hare     skittish loner, tiny yield
 *   Animal_Boar     defensive: ignores you until hurt, then gores and charges
 *   Animal_Bear     defensive, mail-thick coat (blunt and pierce do better), huge yield
 *   Animal_Fox      skittish loner, a pelt
 *   (Enemy_Wolf is now an aggressive animal too: fur instead of coin)
 */
namespace DAEnemyPresets
{
	/** Item the boss drops. It must exist as a DAItem asset to drop; until then it is skipped with a warning. */
	DAENCOUNTERS_API extern const FName BossTrophyItemId;

	DAENCOUNTERS_API TArray<FName> GetAllIds();

	/** A new transient definition for a preset ID, or null if the ID is not a preset. Used by tests and the shared lookup. */
	DAENCOUNTERS_API UDAEnemyDefinition* Create(FName Id, UObject* Outer);

	/** The shared, rooted instance of a preset (created on first use), or null. */
	DAENCOUNTERS_API const UDAEnemyDefinition* FindPreset(FName Id);

	/** The definition for an enemy ID: the DAEnemy asset if one exists, otherwise the preset, otherwise null. */
	DAENCOUNTERS_API const UDAEnemyDefinition* FindDefinition(FName Id);

	/** A starter table: wolves, bandits, skeletons and a brute. No boss. */
	DAENCOUNTERS_API UDASpawnTable* CreateWildsTable(UObject* Outer);

	/** A starter hunting table: deer herds, hares, boar, foxes, the odd bear and wolves. */
	DAENCOUNTERS_API UDASpawnTable* CreateHuntingGroundsTable(UObject* Outer);

	/** High, rough ground: wolf packs, a few deer, foxes and the odd bear. */
	DAENCOUNTERS_API UDASpawnTable* CreateUplandsTable(UObject* Outer);
}
