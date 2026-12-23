// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Enemies/DASpawnTable.h"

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
 *   Animal_Horse    skittish wild herds, the fastest thing on four legs; not rideable (riding is its own feature)
 *   (Enemy_Wolf is now an aggressive animal too: fur instead of coin)
 *
 * From the world lore (Docs/Lore, Docs/TDD/14-Lore-Enemies.md):
 *   Enemy_Rootrot_*         the Rootrot's beasts, root-touched people and the severed roots themselves (faction Rootrot)
 *   Enemy_Outlaw_<Power>    one outlaw kind per power, e.g. Enemy_Outlaw_EmberCrown, the Hearthcrown poacher
 *   Enemy_Deserter_<Power>  one deserter kind per power, e.g. Enemy_Deserter_LastWard, a Ward crossbowman who ran
 *   Enemy_Barrow_Warrior    skeletal warrior: mailed, slow, a heavy overhead (faction Undead)
 *   Enemy_Barrow_Ghoul      crypt ghoul: fast and fragile, pounces (faction Undead)
 *   Boss_GraftKnot          the Knot at the Graft-Stone: severed runs grown back together (Rootrot)
 *   Boss_SealEater          the Seal-Eater, a Coinsworn captain who broke his contract
 *   Boss_PyreWarden         the Pyre-Warden, an Ashen Bell zealot who burns fields standing
 *   Boss_HillReturned       the One the Hills Gave Back, a root-taken Barrow chieftain
 *   Boss_BarrowWight        the Barrow-Wight, a king from before the old order, in the last chamber of a barrow dungeon
 * Every boss drops a trophy item that exists as a DAItem code preset (DAItemPresets), so it drops before any asset does.
 */
namespace DAEnemyPresets
{
	/** The Hollow Warlord's trophy, Item_WarlordBanner (a DAItem code preset; an asset of the same name replaces it). */
	DAENCOUNTERS_API extern const FName BossTrophyItemId;

	/** Enemies of this faction are the Rootrot's: blighted beasts, the root-touched and the roots. */
	DAENCOUNTERS_API extern const FName RootrotFaction;

	/** Outlaws and deserters of every power fight as this faction; OriginFaction says which power they came from. */
	DAENCOUNTERS_API extern const FName OutlawFaction;

	/** The dead that walk: old skeletons and everything in the barrows. */
	DAENCOUNTERS_API extern const FName UndeadFaction;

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

	/** Open grassland: one herd of wild horses, a few hares and the odd fox. */
	DAENCOUNTERS_API UDASpawnTable* CreateWildHerdsTable(UObject* Outer);

	// ---- From the world lore ----

	/** The ten powers' faction IDs, elder five first (IDs predate the display names: Faction_EmberCrown = Hearthcrown). */
	DAENCOUNTERS_API const TArray<FName>& GetPowerFactionIds();

	/** Every Rootrot preset (beasts, root-touched, roots), not counting bosses. */
	DAENCOUNTERS_API TArray<FName> GetRootrotIds();

	/** The dead of the barrow dungeons, not counting the boss. */
	DAENCOUNTERS_API TArray<FName> GetBarrowIds();

	/** The outlaw and the deserter preset of one power, outlaw first. Empty for an unknown faction. */
	DAENCOUNTERS_API TArray<FName> GetOutlawIds(FName OriginFaction);

	/** Every boss preset, the Hollow Warlord first. */
	DAENCOUNTERS_API TArray<FName> GetBossIds();

	/** The trophy item a boss preset always drops, or None if the ID is not a boss preset. */
	DAENCOUNTERS_API FName GetTrophyItemId(FName BossId);

	/** Blighted ground: root-touched, rootsick beasts and severed runs, with the odd rejoined root or root-gnawed bear. */
	DAENCOUNTERS_API UDASpawnTable* CreateRootrotTable(UObject* Outer);

	/** An outlaw camp of one power: its outlaws, a deserter or two, and the odd common bandit. Null for an unknown faction. */
	DAENCOUNTERS_API UDASpawnTable* CreateOutlawCampTable(FName OriginFaction, UObject* Outer);

	/** A boss lair: exactly one boss on a long respawn, plus the followers that fit it. Null if BossId is not a boss preset. */
	DAENCOUNTERS_API UDASpawnTable* CreateBossLairTable(FName BossId, UObject* Outer);

	/**
	 * The starter table a spawn region picked from its dropdown. Faction is read for OutlawCamp, Boss for BossLair.
	 * Null when that faction or boss is not one the presets know.
	 */
	DAENCOUNTERS_API UDASpawnTable* CreateStarterTable(EDAStarterSpawnTable Kind, FName Faction, FName Boss, UObject* Outer);
}
