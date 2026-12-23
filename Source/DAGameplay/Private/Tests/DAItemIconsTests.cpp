// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Item and recipe icons (Content/DarkAge/Data/ItemIcons.json). Needs no icon pack: texture existence is faked.
// Run: Window > Test Automation, filter "DA.Gameplay.ItemIcons".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Items/DAItemDataImport.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemIcons.h"
#include "Items/DAItemPresets.h"
#include "Items/DAItemTags.h"
#include "Items/DARecipeDefinition.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAItemIconsTests
{
	constexpr EAutomationTestFlags ItemIconsTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const TCHAR* const SampleTable = TEXT(R"({
		"TextureRoot":"/Game/Pack",
		"Items":{"Item_Herbs":"T_Herbs","Item_IronIngot":"T_Ingot"},
		"ItemSuffixRules":[{"Match":"SmokedHam","Icon":"T_Ham"}],
		"ItemTagRules":[{"Match":"Item.Not.A.Tag","Icon":"T_Wrong"},{"Match":"Item.Material","Icon":"T_Material"}],
		"RecipeOutputTagRules":[{"Match":"Item.Gear.Weapon","Icon":"T_WeaponPage"}],
		"RecipeDefault":"T_Page"
	})");
}

using namespace DAItemIconsTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAItemIconsLookupTest, "DA.Gameplay.ItemIcons.LooksUpByIdSuffixThenTag", ItemIconsTestFlags)
bool FDAItemIconsLookupTest::RunTest(const FString& Parameters)
{
	FDAItemIconTable Table;
	FString Error;
	TestFalse(TEXT("Not JSON fails"), DAItemIcons::ParseTable(TEXT("{ not json"), Table, Error));
	if (!TestTrue(TEXT("Sample parses"), DAItemIcons::ParseTable(SampleTable, Table, Error)))
	{
		return false;
	}
	const FGameplayTagContainer Herb(DAItemTags::Item_Material_Herb.GetTag());
	const FGameplayTagContainer Weapon(DAItemTags::Item_Gear_Weapon.GetTag());
	TestEqual(TEXT("Exact ID beats tag"), DAItemIcons::FindItemIcon(Table, TEXT("Item_Herbs"), Herb).ToString(), FString(TEXT("/Game/Pack/T_Herbs.T_Herbs")));
	TestEqual(TEXT("Suffix"), DAItemIcons::FindItemIcon(Table, TEXT("Item_NorthernSmokedHam"), Herb).ToString(), FString(TEXT("/Game/Pack/T_Ham.T_Ham")));
	TestEqual(TEXT("Parent tag, unknown tag passed over"), DAItemIcons::FindItemIcon(Table, TEXT("Item_Other"), Herb).ToString(), FString(TEXT("/Game/Pack/T_Material.T_Material")));
	TestTrue(TEXT("No match, no icon"), DAItemIcons::FindItemIcon(Table, TEXT("Item_Other"), Weapon).IsNull());
	TestEqual(TEXT("Weapon recipe page"), DAItemIcons::FindRecipeIcon(Table, Weapon).ToString(), FString(TEXT("/Game/Pack/T_WeaponPage.T_WeaponPage")));
	TestEqual(TEXT("Default recipe page"), DAItemIcons::FindRecipeIcon(Table, FGameplayTagContainer()).ToString(), FString(TEXT("/Game/Pack/T_Page.T_Page")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAItemIconsApplyTest, "DA.Gameplay.ItemIcons.FillsOnlyMissingIcons", ItemIconsTestFlags)
bool FDAItemIconsApplyTest::RunTest(const FString& Parameters)
{
	FDAItemIconTable Table;
	FString Error;
	if (!TestTrue(TEXT("Sample parses"), DAItemIcons::ParseTable(SampleTable, Table, Error)))
	{
		return false;
	}
	TStrongObjectPtr<UPackage> Package(NewObject<UPackage>(nullptr, TEXT("/Temp/DAItemIconsApply"), RF_Transient));
	TMap<FName, TObjectPtr<UDAItemDefinition>> Items;
	for (const FName Id : {FName(TEXT("Item_Herbs")), FName(TEXT("Item_IronIngot")), FName(TEXT("Item_Sword"))})
	{
		Items.Add(Id, DAItemPresets::CreateItem(Id, Package.Get()));
	}
	TMap<FName, TObjectPtr<UDARecipeDefinition>> Recipes;
	for (const FName Id : {FName(TEXT("Recipe_SmeltIron")), FName(TEXT("Recipe_Sword"))})
	{
		Recipes.Add(Id, DAItemPresets::CreateRecipe(Id, Package.Get()));
	}
	const FSoftObjectPath Own(TEXT("/Game/Own/T_Own.T_Own"));
	Items[TEXT("Item_Herbs")]->Icon = TSoftObjectPtr<UTexture2D>(Own);

	DAItemIcons::Apply(Table, Items, Recipes, [](const FString&) { return false; });
	TestTrue(TEXT("Missing pack leaves the icon unset"), Items[TEXT("Item_IronIngot")]->Icon.IsNull());
	TestTrue(TEXT("Missing pack leaves the recipe unset"), Recipes[TEXT("Recipe_SmeltIron")]->Icon.IsNull());

	DAItemIcons::Apply(Table, Items, Recipes, [](const FString&) { return true; });
	TestEqual(TEXT("An icon already set stays"), Items[TEXT("Item_Herbs")]->Icon.ToString(), Own.ToString());
	TestEqual(TEXT("Ingot gets its texture"), Items[TEXT("Item_IronIngot")]->Icon.ToString(), FString(TEXT("/Game/Pack/T_Ingot.T_Ingot")));
	TestEqual(TEXT("Recipe shows what it makes"), Recipes[TEXT("Recipe_SmeltIron")]->Icon.ToString(), FString(TEXT("/Game/Pack/T_Ingot.T_Ingot")));
	TestTrue(TEXT("Sword has no texture"), Items[TEXT("Item_Sword")]->Icon.IsNull());
	TestEqual(TEXT("Sword recipe shows a weapon page"), Recipes[TEXT("Recipe_Sword")]->Icon.ToString(), FString(TEXT("/Game/Pack/T_WeaponPage.T_WeaponPage")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAItemIconsProjectTableTest, "DA.Gameplay.ItemIcons.ProjectTableCoversMaterialsAndRecipes", ItemIconsTestFlags)
bool FDAItemIconsProjectTableTest::RunTest(const FString& Parameters)
{
	const FDAItemIconTable Table = DAItemIcons::LoadProjectTable();
	if (!TestTrue(TEXT("ItemIcons.json loads"), !Table.TextureRoot.IsEmpty() && !Table.Items.IsEmpty()))
	{
		return false;
	}
	TStrongObjectPtr<UPackage> Package(NewObject<UPackage>(nullptr, TEXT("/Temp/DAItemIconsProject"), RF_Transient));
	TMap<FName, TObjectPtr<UDAItemDefinition>> Items;
	for (const FName Id : DAItemPresets::GetItemIds())
	{
		Items.Add(Id, DAItemPresets::CreateItem(Id, Package.Get()));
	}
	for (const FDAItemDataRow& Row : DAItemDataImport::LoadProjectItems())
	{
		if (!Items.Contains(Row.Id))
		{
			Items.Add(Row.Id, DAItemDataImport::CreateItem(Row, Package.Get()));
		}
	}
	TMap<FName, TObjectPtr<UDARecipeDefinition>> Recipes;
	for (const FName Id : DAItemPresets::GetRecipeIds())
	{
		Recipes.Add(Id, DAItemPresets::CreateRecipe(Id, Package.Get()));
	}
	DAItemIcons::Apply(Table, Items, Recipes, [](const FString&) { return true; });

	for (const TPair<FName, TObjectPtr<UDAItemDefinition>>& Pair : Items)
	{
		if (Pair.Value && Pair.Value->ItemTags.HasTag(DAItemTags::Item_Material))
		{
			TestFalse(*FString::Printf(TEXT("%s has an icon"), *Pair.Key.ToString()), Pair.Value->Icon.IsNull());
		}
	}
	for (const TPair<FName, TObjectPtr<UDARecipeDefinition>>& Pair : Recipes)
	{
		TestTrue(*FString::Printf(TEXT("%s has an icon"), *Pair.Key.ToString()), Pair.Value && !Pair.Value->Icon.IsNull());
	}
	return true;
}

#endif
