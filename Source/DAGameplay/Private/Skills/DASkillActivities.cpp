// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Skills/DASkillActivities.h"
#include "Items/DARecipeDefinition.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillPresets.h"

FName DASkillActivities::ForWeapon(EDAWeaponKind Kind)
{
	// Spelled out rather than read from reflection, so renaming an enum entry can't silently rename a save key.
	const TCHAR* Name = TEXT("Unarmed");
	switch (Kind)
	{
	case EDAWeaponKind::Unarmed: Name = TEXT("Unarmed"); break;
	case EDAWeaponKind::Dagger: Name = TEXT("Dagger"); break;
	case EDAWeaponKind::Sword: Name = TEXT("Sword"); break;
	case EDAWeaponKind::Axe: Name = TEXT("Axe"); break;
	case EDAWeaponKind::Spear: Name = TEXT("Spear"); break;
	case EDAWeaponKind::Bow: Name = TEXT("Bow"); break;
	case EDAWeaponKind::Staff: Name = TEXT("Staff"); break;
	}
	return FDASkillLogic::MakeActivity(DASkillPresets::WeaponPrefix, FString(Name));
}

TArray<FName> DASkillActivities::ForRecipe(const UDARecipeDefinition& Recipe)
{
	TArray<FName> Out;
	Out.Add(FDASkillLogic::MakeActivity(DASkillPresets::RecipePrefix, Recipe.GetRecipeId().ToString()));
	for (const FGameplayTag& Tag : Recipe.RecipeTags)
	{
		Out.AddUnique(Tag.GetTagName());
	}
	return Out;
}

FName DASkillActivities::ForRepair()
{
	return FDASkillLogic::MakeActivity(DASkillPresets::RepairPrefix, FString(TEXT("Gear")));
}

FName DASkillActivities::ForGather(const FString& NodeKindName)
{
	return FDASkillLogic::MakeActivity(DASkillPresets::GatherPrefix, NodeKindName);
}
