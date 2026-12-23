// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class UDAItemDefinition;
class UDARecipeDefinition;

/**
 * A starter set of items and recipes defined in code, so hunting, gathering, jobs and the six weapon kinds work before
 * any DAItem or DARecipe asset exists. Real assets win: an asset with the same name replaces its preset in the catalog,
 * so designers take one over by creating the asset (icon, mesh, tuning) in the editor. Numbers are first-pass tuning.
 *
 *   Animal goods   Item_RawMeat, Item_Hide, Item_Fur, Item_Bone, Item_Sinew, Item_Antler
 *   Food           Item_CookedMeat, Item_SaltedMeat, Item_SpoiledMeat
 *   Gathered       Item_Log, Item_Stone, Item_IronOre, Item_Herbs, Item_Salt
 *   Worked         Item_Plank, Item_IronIngot, Item_Leather, Item_Arrow
 *   Weapons        Item_Dagger, Item_Sword, Item_Axe, Item_Spear, Item_Bow, Item_Staff
 *   Armour         Item_Robe (cloth), Item_LeatherJerkin, Item_MailShirt, Item_PlateCuirass
 *   Rootrot        Item_PaleRoot, Item_GreySap, Item_BlightedMeat, Item_BlightedHide, Item_RootWardensTally,
 *                  Item_GraftingKnife, Item_RootHook (dropped by the Rootrot enemies and root-cutters)
 *   Trophies       Item_WarlordBanner, Item_GraftHeartwood, Item_CompanySeal, Item_PyreBell, Item_RootBoundTorc (one per boss)
 *   Seasoned       Item_BlackOakLog/Plank, Item_DeepOre, Item_FineSteelIngot, Item_Moonwort, Item_OakTannedLeather and their goods
 *   Master         Item_BarrowYewLog, Item_YewStave, Item_PaleOre, Item_PaleIngot, Item_Mandrake, Item_BoiledLeather and their goods
 *                  (both tiers need a skill level to gather or make; see "Harder work for practised hands" in 14-Skills.md)
 *   Catalysts      Item_BarrowAlloy, Item_GhoulTalon (rare, from the dead in barrow dungeons)
 *   Catalysts      Item_BarrowAlloy, Item_GhoulTalon (rare, from the dead in barrow dungeons), Item_RootrotCore (rare, from
 *                  Rootrot warrens)
 *   Salvage        Item_BrokenWeapon, Item_SplitMail, Item_TornLeathers (from outlaws in bandit hideouts)
 *   Trophies       Item_WarlordBanner, Item_GraftHeartwood, Item_CompanySeal, Item_PyreBell, Item_RootBoundTorc,
 *                  Item_WightCrown (one per boss)
 *   Recipes        cooking, salting, tanning (also salt-tanning grey-veined hides), sawing, smelting (also salvage), fletching, and one recipe per weapon and armour
 */
namespace DAItemPresets
{
	DAGAMEPLAY_API TArray<FName> GetItemIds();
	DAGAMEPLAY_API TArray<FName> GetRecipeIds();

	/** A new transient item definition for a preset ID, or null if the ID is not a preset. */
	DAGAMEPLAY_API UDAItemDefinition* CreateItem(FName Id, UObject* Outer);

	/** A new transient recipe definition for a preset ID, or null if the ID is not a preset. */
	DAGAMEPLAY_API UDARecipeDefinition* CreateRecipe(FName Id, UObject* Outer);
}
