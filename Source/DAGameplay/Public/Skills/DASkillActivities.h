// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAWeaponTypes.h"

class UDARecipeDefinition;

/**
 * The activity names the server reports for each kind of use, in one place so skills (assets and presets) and the
 * code that reports uses always agree. Skills match these by key or dotted prefix (see FDASkillActivity).
 */
namespace DASkillActivities
{
	/** "Weapon.Sword", "Weapon.Unarmed", ... */
	DAGAMEPLAY_API FName ForWeapon(EDAWeaponKind Kind);

	/** "Recipe.<RecipeId>" followed by the name of every recipe tag (so a skill can train on "Craft.Smithing"). */
	DAGAMEPLAY_API TArray<FName> ForRecipe(const UDARecipeDefinition& Recipe);

	/** "Repair.Gear": mending worn gear at a station. */
	DAGAMEPLAY_API FName ForRepair();

	/** "Gather.<NodeKind>", for example "Gather.IronVein". */
	DAGAMEPLAY_API FName ForGather(const FString& NodeKindName);
}
