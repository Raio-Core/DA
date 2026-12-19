// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Checks that skills are wired to the rest of the game: every weapon kind, preset recipe and player state agree with
// the skill presets. Needs the engine (it reads class defaults and creates transient recipe objects), so unlike
// DASkillTests.cpp it was not run in the stand-in build.
// Run: filter "DA.Gameplay.Skills.Wiring".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAPlayerState.h"
#include "Items/DAItemPresets.h"
#include "Items/DARecipeDefinition.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillComponent.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillPresets.h"
#include "UObject/Package.h"

namespace DASkillWiringTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDASkillCatalog MakePresetCatalog()
	{
		FDASkillCatalog Catalog;
		for (const FDASkillSpec& Spec : DASkillPresets::MakeAll())
		{
			Catalog.Add(Spec);
		}
		return Catalog;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillWiringWeaponsTest, "DA.Gameplay.Skills.Wiring.EveryWeaponKindHasASkill", DASkillWiringTests::TestFlags)
bool FDASkillWiringWeaponsTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DASkillWiringTests::MakePresetCatalog();
	const UEnum* Kinds = StaticEnum<EDAWeaponKind>();
	for (int32 Index = 0; Index < Kinds->NumEnums() - 1; ++Index)
	{
		const EDAWeaponKind Kind = static_cast<EDAWeaponKind>(Kinds->GetValueByIndex(Index));
		const FName Activity = DASkillActivities::ForWeapon(Kind);
		TestEqual(FString::Printf(TEXT("%s trained by one skill"), *Activity.ToString()),
			Catalog.FindMatches(MakeArrayView(&Activity, 1)).Num(), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillWiringRecipesTest, "DA.Gameplay.Skills.Wiring.EveryPresetRecipeHasASkill", DASkillWiringTests::TestFlags)
bool FDASkillWiringRecipesTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DASkillWiringTests::MakePresetCatalog();
	for (const FName RecipeId : DAItemPresets::GetRecipeIds())
	{
		const UDARecipeDefinition* Recipe = DAItemPresets::CreateRecipe(RecipeId, GetTransientPackage());
		if (!TestNotNull(FString::Printf(TEXT("%s builds"), *RecipeId.ToString()), Recipe))
		{
			continue;
		}
		const TArray<FName> Activities = DASkillActivities::ForRecipe(*Recipe);
		TestEqual(FString::Printf(TEXT("%s trained by one skill"), *RecipeId.ToString()), Catalog.FindMatches(Activities).Num(), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillWiringPlayerStateTest, "DA.Gameplay.Skills.Wiring.PlayerStateHasSkills", DASkillWiringTests::TestFlags)
bool FDASkillWiringPlayerStateTest::RunTest(const FString& Parameters)
{
	const ADAPlayerState* Defaults = GetDefault<ADAPlayerState>();
	const UDASkillComponent* Skills = Defaults ? Defaults->GetSkillComponent() : nullptr;
	if (TestNotNull(TEXT("Player state has a skill component"), Skills))
	{
		TestTrue(TEXT("It replicates"), Skills->GetIsReplicated());
		TestEqual(TEXT("A fresh player is level 1 in everything"), Skills->GetSkillLevel(FName(TEXT("Skill_Swords"))), 1);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
