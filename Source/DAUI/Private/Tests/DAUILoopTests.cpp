// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the first loop's screen logic: crafting rows, merchant rows, the "+3 Log" feed and loot claims.
// Run: Window > Test Automation, filter "DA.UI.Loop".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Loop/DAUILoopLogic.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAUILoopTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	class FCatalog : public FDAItemCatalog
	{
	public:
		FCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DAUILoopTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
		}

		void AddItem(FName ItemId, int32 MaxStack)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->MaxStack = MaxStack;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
		}

		UDARecipeDefinition* AddRecipe(FName RecipeId, TArray<FDAItemAmount> Inputs, TArray<FDAItemAmount> Outputs, float Seconds)
		{
			UDARecipeDefinition* Def = NewObject<UDARecipeDefinition>(Package.Get(), RecipeId, RF_Transient);
			Def->Inputs = MoveTemp(Inputs);
			Def->Outputs = MoveTemp(Outputs);
			Def->CraftSeconds = Seconds;
			Recipes.Add(RecipeId, TStrongObjectPtr<UDARecipeDefinition>(Def));
			return Def;
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override
		{
			const TStrongObjectPtr<UDARecipeDefinition>* Found = Recipes.Find(RecipeId);
			return Found ? Found->Get() : nullptr;
		}

	private:
		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
		TMap<FName, TStrongObjectPtr<UDARecipeDefinition>> Recipes;
	};

	const FName Log(TEXT("Item_Log"));
	const FName Plank(TEXT("Item_Plank"));
	const FName Ore(TEXT("Item_IronOre"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUILoopRecipeRowTest, "DA.UI.Loop.RecipeRow", DAUILoopTests::TestFlags)
bool FDAUILoopRecipeRowTest::RunTest(const FString& Parameters)
{
	using namespace DAUILoopTests;
	FCatalog Catalog;
	Catalog.AddItem(Log, 20);
	Catalog.AddItem(Plank, 40);
	const UDARecipeDefinition* Saw = Catalog.AddRecipe(TEXT("Recipe_SawPlanks"), {FDAItemAmount(Log, 2)}, {FDAItemAmount(Plank, 2)}, 5.f);

	FDAInventory Bag;
	Bag.Initialize(3);
	Bag.AddItem(Catalog, Log, 5);
	const FDAUIRecipeRow Row = DAUILoopLogic::MakeRecipeRow(Catalog, *Saw, Bag);
	TestEqual(TEXT("Two logs each, five held: twice"), Row.TimesFromStock, 2);
	TestTrue(TEXT("Can craft"), Row.bCanCraft);
	TestEqual(TEXT("Have"), Row.Inputs[0].Have, 5);
	TestEqual(TEXT("Need"), Row.Inputs[0].Need, 2);
	TestEqual(TEXT("Makes"), Row.Outputs[0].Need, 2);
	TestEqual(TEXT("Seconds"), Row.Seconds, 5.f);

	FDAInventory Poor;
	Poor.Initialize(3);
	Poor.AddItem(Catalog, Log, 1);
	const FDAUIRecipeRow PoorRow = DAUILoopLogic::MakeRecipeRow(Catalog, *Saw, Poor);
	TestFalse(TEXT("One log is not enough"), PoorRow.bCanCraft);
	TestEqual(TEXT("Zero times"), PoorRow.TimesFromStock, 0);
	TestEqual(TEXT("Blocker says why"), static_cast<int32>(PoorRow.Blocker), static_cast<int32>(EDAInventoryResult::NotEnoughItems));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUILoopMerchantRowTest, "DA.UI.Loop.MerchantRow", DAUILoopTests::TestFlags)
bool FDAUILoopMerchantRowTest::RunTest(const FString& Parameters)
{
	using namespace DAUILoopTests;
	const FDAMerchantLine Line(Log, 2, 4, 3, 10);

	FDAUIMerchantRow Row = DAUILoopLogic::MakeMerchantRow(0, Line, 20, 9, 100, 50);
	TestEqual(TEXT("Buy: 9 coin at 4 = 2, shelf 3"), Row.MaxPlayerBuy, 2);
	TestEqual(TEXT("Sell: 20 held, shelf room 7"), Row.MaxPlayerSell, 7);

	Row = DAUILoopLogic::MakeMerchantRow(0, Line, 20, 1000, 9, 50);
	TestEqual(TEXT("Buy: shelf 3"), Row.MaxPlayerBuy, 3);
	TestEqual(TEXT("Sell: merchant purse 9 at 2 = 4"), Row.MaxPlayerSell, 4);

	Row = DAUILoopLogic::MakeMerchantRow(0, Line, 20, 1000, 1000, 2);
	TestEqual(TEXT("Buy: trade cap"), Row.MaxPlayerBuy, 2);
	TestEqual(TEXT("Sell: trade cap"), Row.MaxPlayerSell, 2);

	const FDAMerchantLine SellOnly(Log, 0, 4, 3, 10);
	Row = DAUILoopLogic::MakeMerchantRow(1, SellOnly, 20, 1000, 1000, 50);
	TestEqual(TEXT("Does not buy: nothing to sell"), Row.MaxPlayerSell, 0);
	TestEqual(TEXT("Line index kept"), Row.LineIndex, 1);

	const FDAMerchantLine OverFull(Log, 2, 4, 12, 10);
	Row = DAUILoopLogic::MakeMerchantRow(0, OverFull, 20, 0, 1000, 50);
	TestEqual(TEXT("Shelf above its limit: no selling, no negative"), Row.MaxPlayerSell, 0);
	TestEqual(TEXT("No coin: no buying"), Row.MaxPlayerBuy, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUILoopDiffTest, "DA.UI.Loop.FeedDiff", DAUILoopTests::TestFlags)
bool FDAUILoopDiffTest::RunTest(const FString& Parameters)
{
	using namespace DAUILoopTests;
	FCatalog Catalog;
	Catalog.AddItem(Log, 5);
	Catalog.AddItem(Plank, 40);
	Catalog.AddItem(Ore, 20);
	FDAInventory Bag;
	Bag.Initialize(4);
	Bag.AddItem(Catalog, Log, 7); // two stacks
	Bag.AddItem(Catalog, Ore, 2);
	const TMap<FName, int32> Before = DAUILoopLogic::CountItems(Bag);
	TestEqual(TEXT("Counts across stacks"), Before.FindRef(Log), 7);

	Bag.RemoveItem(Log, 2);
	Bag.RemoveItem(Ore, 2);
	Bag.AddItem(Catalog, Plank, 4);
	const TArray<FDAUIItemDelta> Diff = DAUILoopLogic::DiffCounts(Before, DAUILoopLogic::CountItems(Bag));
	if (!TestEqual(TEXT("Three changes"), Diff.Num(), 3))
	{
		return false;
	}
	TestTrue(TEXT("Gains first"), Diff[0].ItemId == Plank && Diff[0].Delta == 4);
	TestTrue(TEXT("Then losses by name"), Diff[1].ItemId == Ore && Diff[1].Delta == -2);
	TestTrue(TEXT("Log loss"), Diff[2].ItemId == Log && Diff[2].Delta == -2);
	TestEqual(TEXT("No change, no lines"), DAUILoopLogic::DiffCounts(Before, Before).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUILoopClaimTest, "DA.UI.Loop.ClaimSecondsLeft", DAUILoopTests::TestFlags)
bool FDAUILoopClaimTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Rounds up"), DAUILoopLogic::ClaimSecondsLeft(100.2, 90.0), 11);
	TestEqual(TEXT("Open once passed"), DAUILoopLogic::ClaimSecondsLeft(50.0, 90.0), 0);
	TestEqual(TEXT("Exactly now is open"), DAUILoopLogic::ClaimSecondsLeft(90.0, 90.0), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
