// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Which station a recipe needs. Needs the gameplay tag manager, so editor/game only (no stand-in build).
// Run: filter "DA.Gameplay.Loop.Crafting".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Crafting/DACraftingSettings.h"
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
	TestTrue(TEXT("Remedies at the alchemist's table"), FDACraftingRules::GetPresetStation(TEXT("Recipe_HealingPoultice")) == Station_Alchemy.GetTag());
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACraftingDesignerRulesTest, "DA.Gameplay.Loop.Crafting.DesignerRules", DACraftingStationTests::TestFlags)
bool FDACraftingDesignerRulesTest::RunTest(const FString& Parameters)
{
	using namespace DACraftingTags;
	// A package of its own, so the recipe names can't meet another test's objects.
	const FString PackageName = FString::Printf(TEXT("/Temp/DACraftingRules_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
	UPackage* Package = CreatePackage(*PackageName);
	Package->SetFlags(RF_Transient);
	UDARecipeDefinition* Sword = NewObject<UDARecipeDefinition>(Package, TEXT("Recipe_Sword"), RF_Transient);
	Sword->RequiredSkill = TEXT("Skill_Smithing");
	Sword->RequiredSkillLevel = 40;
	UDARecipeDefinition* Bread = NewObject<UDARecipeDefinition>(Package, TEXT("Recipe_BakeBread"), RF_Transient);

	UDACraftingSettings* Settings = GetMutableDefault<UDACraftingSettings>();
	TGuardValue<TArray<FDARecipeRule>> RecipeGuard(Settings->Recipes, TArray<FDARecipeRule>());
	TGuardValue<TArray<FDACraftingStationInfo>> StationGuard(Settings->Stations, TArray<FDACraftingStationInfo>());
	TGuardValue<bool> GateGuard(Settings->bEnforceSkillGates, true);

	TestTrue(TEXT("Enabled without a rule"), FDACraftingRules::IsEnabled(*Sword));
	TestEqual(TEXT("The recipe's own gate"), FDACraftingRules::GetSkillGate(*Sword).Level, 40);
	TestFalse(TEXT("A forge bakes no bread"), FDACraftingRules::IsMadeAt(Station_Forge, *Bread));

	FDACraftingStationInfo& Forge = Settings->Stations.AddDefaulted_GetRef();
	Forge.StationTag = Station_Forge;
	Forge.ExtraRecipes.Add(TEXT("Recipe_BakeBread"));
	TestTrue(TEXT("Unless designers list it"), FDACraftingRules::IsMadeAt(Station_Forge, *Bread));
	TestTrue(TEXT("The hearth still does"), FDACraftingRules::IsMadeAt(Station_Hearth, *Bread));
	TestTrue(TEXT("No entry for the hearth"), FDACraftingRules::FindStationInfo(Station_Hearth) == nullptr);

	FDARecipeRule& Rule = Settings->Recipes.AddDefaulted_GetRef();
	Rule.RecipeId = TEXT("Recipe_Sword");
	TestTrue(TEXT("A rule that overrides nothing changes nothing"), FDACraftingRules::GetRequiredStation(*Sword) == Station_Forge.GetTag());
	Rule.bEnabled = false;
	Rule.bOverrideStation = true;
	Rule.StationTag = Station_Workbench;
	Rule.bOverrideSkill = true;
	Rule.RequiredSkill = TEXT("Skill_Woodworking");
	Rule.RequiredSkillLevel = 5;
	TestFalse(TEXT("Switched off"), FDACraftingRules::IsEnabled(*Sword));
	TestTrue(TEXT("Moved to the workbench"), FDACraftingRules::GetRequiredStation(*Sword) == Station_Workbench.GetTag());
	TestTrue(TEXT("New gate"), FDACraftingRules::GetSkillGate(*Sword).Skill == FName(TEXT("Skill_Woodworking")) && FDACraftingRules::GetSkillGate(*Sword).Level == 5);
	Rule.StationTag = FGameplayTag();
	TestFalse(TEXT("An empty station means by hand"), FDACraftingRules::GetRequiredStation(*Sword).IsValid());
	Settings->bEnforceSkillGates = false;
	TestTrue(TEXT("Gates off"), FDACraftingRules::GetSkillGate(*Sword).Skill.IsNone());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
