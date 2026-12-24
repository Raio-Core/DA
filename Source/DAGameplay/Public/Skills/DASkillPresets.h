// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Skills/DASkillTypes.h"

/**
 * Starting skills in code, so progression works before anyone makes a DASkill asset. A real asset with the same ID
 * wins (the same rule as DAItemPresets). Every number is a proposal.
 *
 *   Combat (one per weapon kind): Brawling, Daggers, Swords, Axes, Spears, Archery, Staves.
 *     Trained by landing hits with that weapon; up to +50% damage and -25% stamina per swing at the top.
 *   Gathering: Woodcutting (trees), Mining (rock, iron, salt), Herbalism (herbs).
 *     Trained by each successful gather; up to double the yield on average at the top.
 *   Crafting: Smithing, Leatherworking, Woodworking, Cooking, each trained by its preset recipes.
 *     Up to 40% faster crafts at the top.
 *   Checks: Lockpicking, trained by trying locks. Adds to the d20 (FDAWorldDiceRules), so it has no effect of its own.
 */
namespace DASkillPresets
{
	DAGAMEPLAY_API TArray<FDASkillSpec> MakeAll();

	/** Activity prefixes the server reports, so assets and code agree on spelling. */
	inline const TCHAR* const WeaponPrefix = TEXT("Weapon");
	inline const TCHAR* const GatherPrefix = TEXT("Gather");
	inline const TCHAR* const RecipePrefix = TEXT("Recipe");
	inline const TCHAR* const RepairPrefix = TEXT("Repair");
	inline const TCHAR* const MovementPrefix = TEXT("Movement");
	inline const TCHAR* const CheckPrefix = TEXT("Check");
}
