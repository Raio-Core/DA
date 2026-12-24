// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Which station a recipe needs. Needs the gameplay tag manager, so editor/game only (no stand-in build).
// Run: filter "DA.Gameplay.Loop.Crafting".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Crafting/DACraftingStation.h"
#include "Crafting/DACraftingTags.h"
#include "Items/DAItemPresets.h"
#include "Items/DARecipeDefinition.h"
#include "UObject/Package.h"

namespace DACraftingStationTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACraftingStationRulesTest, "DA.Gameplay.Loop.Crafting.StationRules", DACraftingStationTests::TestFlags)
bool FDACraftingStationRulesTest::RunTest(const FString& Parameters)
{
	using namespace DACraftingTags;
	TestTrue(TEXT("A forge serves forge recipes"), FDACraftingRules::StationServes(Station_Forge, Station_Forge));
	TestFalse(TEXT("A workbench does not serve forge recipes"), FDACraftingRules::StationServes(Station_Workbench, Station_Forge));
	TestTrue(TEXT("Any station serves hand recipes"), FDACraftingRules::StationServes(Station_Tannery, FGameplayTag()));
	TestFalse(TEXT("An untagged station serves no station recipe"), FDACraftingRules::StationServes(FGameplayTag(), Station_Hearth));

	TestTrue(TEXT("Smelting at the forge"), FDACraftingRules::GetPresetStation(TEXT("Recipe_SmeltIron")) == Station_Forge.GetTag());
	TestTrue(TEXT("Sawing at the workbench"), FDACraftingRules::GetPresetStation(TEXT("Recipe_SawPlanks")) == Station_Workbench.GetTag());
	TestTrue(TEXT("Tanning at the tannery"), FDACraftingRules::GetPresetStation(TEXT("Recipe_TanHide")) == Station_Tannery.GetTag());
	TestTrue(TEXT("Cooking at a hearth"), FDACraftingRules::GetPresetStation(TEXT("Recipe_CookMeat")) == Station_Hearth.GetTag());
	TestFalse(TEXT("Salting by hand"), FDACraftingRules::GetPresetStation(TEXT("Recipe_SaltMeat")).IsValid());
	TestFalse(TEXT("Unknown recipe by hand"), FDACraftingRules::GetPresetStation(TEXT("Recipe_Nothing")).IsValid());

	// Every code preset recipe is either a known station recipe or Salt Meat, so a new preset is a conscious choice.
	for (const FName RecipeId : DAItemPresets::GetRecipeIds())
	{
		TestTrue(*FString::Printf(TEXT("%s has a station or is hand-made on purpose"), *RecipeId.ToString()),
			FDACraftingRules::GetPresetStation(RecipeId).IsValid() || RecipeId == FName(TEXT("Recipe_SaltMeat")));
	}

	// A recipe's own Station tag beats the preset table.
	UDARecipeDefinition* Recipe = NewObject<UDARecipeDefinition>(GetTransientPackage(), TEXT("Recipe_SawPlanks"), RF_Transient);
	TestTrue(TEXT("Preset when untagged"), FDACraftingRules::GetRequiredStation(*Recipe) == Station_Workbench.GetTag());
	Recipe->RecipeTags.AddTag(Station_Tannery);
	TestTrue(TEXT("Own tag wins"), FDACraftingRules::GetRequiredStation(*Recipe) == Station_Tannery.GetTag());
	TestTrue(TEXT("No body, station recipe: refused"), !FDACraftingRules::CanCraftHere(nullptr, *Recipe));

	UDARecipeDefinition* Hand = NewObject<UDARecipeDefinition>(GetTransientPackage(), TEXT("Recipe_SaltMeat"), RF_Transient);
	TestTrue(TEXT("No body, hand recipe: allowed"), FDACraftingRules::CanCraftHere(nullptr, *Hand));
	TestFalse(TEXT("Salting is no prison recipe"), FDACraftingRules::IsPrisonRecipe(*Hand));

	// The prison workshop: its own recipes need it, and it serves ordinary workbench recipes too.
	for (const TCHAR* PrisonRecipe : {TEXT("Recipe_PrisonShiv"), TEXT("Recipe_LoadedDice"), TEXT("Recipe_BonePick")})
	{
		UDARecipeDefinition* Contraband = NewObject<UDARecipeDefinition>(GetTransientPackage(), PrisonRecipe, RF_Transient);
		TestTrue(*FString::Printf(TEXT("%s needs the prison workshop"), PrisonRecipe), FDACraftingRules::IsPrisonRecipe(*Contraband));
	}
	TestTrue(TEXT("The prison workshop serves workbench recipes"), FDACraftingRules::StationServes(Station_Workbench_Prison, Station_Workbench));
	TestFalse(TEXT("An ordinary workbench can't make contraband"), FDACraftingRules::StationServes(Station_Workbench, Station_Workbench_Prison));
	TestFalse(TEXT("Ordinary station recipes are open to anyone"), FDACraftingRules::IsPrisonRecipe(*Recipe));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
