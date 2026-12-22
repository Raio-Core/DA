// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the actor-free inventory rules. No world, actor or Asset Manager is needed:
// definitions are created as transient objects and served by a test catalog.
// Run: Window > Test Automation, filter "DA.Gameplay.Inventory", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Inventory;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAInventoryTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Serves transient item and recipe definitions to the inventory, standing in for UDAItemCatalogSubsystem. */
	class FTestCatalog : public FDAItemCatalog
	{
	public:
		FTestCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DAInventoryTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
		}

		UDAItemDefinition* AddItem(FName ItemId, int32 MaxStack, float Weight = 0.f)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->MaxStack = MaxStack;
			Def->Weight = Weight;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
			return Def;
		}

		UDARecipeDefinition* AddRecipe(FName RecipeId, TArray<FDAItemAmount> Inputs, TArray<FDAItemAmount> Outputs)
		{
			UDARecipeDefinition* Def = NewObject<UDARecipeDefinition>(Package.Get(), RecipeId, RF_Transient);
			Def->Inputs = MoveTemp(Inputs);
			Def->Outputs = MoveTemp(Outputs);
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

	const FName Wood(TEXT("Item_Wood"));
	const FName SwordItem(TEXT("Item_Sword"));
	const FName Stone(TEXT("Item_Stone"));
	const FName Ore(TEXT("Item_IronOre"));
	const FName Ingot(TEXT("Item_IronIngot"));
	const FName Missing(TEXT("Item_DoesNotExist"));

	void ExpectResult(FAutomationTestBase& Test, const TCHAR* What, EDAInventoryResult Actual, EDAInventoryResult Expected)
	{
		Test.TestEqual(What, UEnum::GetValueAsString(Actual), UEnum::GetValueAsString(Expected));
	}

	void ExpectSlot(FAutomationTestBase& Test, const TCHAR* What, const FDAInventory& Inventory, int32 SlotIndex, FName ItemId, int32 Count)
	{
		if (!Test.TestTrue(*FString::Printf(TEXT("%s: slot %d exists"), What, SlotIndex), Inventory.IsValidSlot(SlotIndex)))
		{
			return;
		}
		const FDAInventorySlot& Slot = Inventory.Slots[SlotIndex];
		if (Count == 0)
		{
			Test.TestTrue(*FString::Printf(TEXT("%s: slot %d is empty"), What, SlotIndex), Slot.IsEmpty() && Slot.ItemId.IsNone());
			return;
		}
		Test.TestEqual(*FString::Printf(TEXT("%s: slot %d item"), What, SlotIndex), Slot.ItemId.ToString(), ItemId.ToString());
		Test.TestEqual(*FString::Printf(TEXT("%s: slot %d count"), What, SlotIndex), Slot.Count, Count);
	}

	void ExpectUnchanged(FAutomationTestBase& Test, const TCHAR* What, const FDAInventory& Inventory, const FDAInventory& Before)
	{
		Test.TestTrue(*FString::Printf(TEXT("%s: inventory unchanged"), What), Inventory.Slots == Before.Slots);
	}
}

using namespace DAInventoryTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryAddStacksTest, "DA.Gameplay.Inventory.Add.StacksThenFillsEmptySlots", TestFlags)
bool FDAInventoryAddStacksTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	Catalog.AddItem(Wood, 10);
	Catalog.AddItem(SwordItem, 1);

	FDAInventory Inv;
	Inv.Initialize(3);

	ExpectResult(*this, TEXT("Add 7 wood"), Inv.AddItem(Catalog, Wood, 7), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("After 7"), Inv, 0, Wood, 7);

	ExpectResult(*this, TEXT("Add 5 wood"), Inv.AddItem(Catalog, Wood, 5), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Top-up"), Inv, 0, Wood, 10);
	ExpectSlot(*this, TEXT("Overflow"), Inv, 1, Wood, 2);

	ExpectResult(*this, TEXT("Add sword"), Inv.AddItem(Catalog, SwordItem, 1), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Sword"), Inv, 2, SwordItem, 1);

	ExpectResult(*this, TEXT("Add 1 wood"), Inv.AddItem(Catalog, Wood, 1), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Tops up partial stack"), Inv, 1, Wood, 3);
	TestEqual(TEXT("Wood total"), Inv.CountItem(Wood), 13);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryAddNoSpaceTest, "DA.Gameplay.Inventory.Add.RejectsWhenNoSpace", TestFlags)
bool FDAInventoryAddNoSpaceTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	Catalog.AddItem(Wood, 10);
	Catalog.AddItem(SwordItem, 1);

	FDAInventory Inv;
	Inv.Initialize(2);
	ExpectResult(*this, TEXT("Add 15 wood"), Inv.AddItem(Catalog, Wood, 15), EDAInventoryResult::Success);

	const FDAInventory Before = Inv;
	ExpectResult(*this, TEXT("Add 6 wood"), Inv.AddItem(Catalog, Wood, 6), EDAInventoryResult::NotEnoughSpace);
	ExpectUnchanged(*this, TEXT("Add 6 wood"), Inv, Before);
	ExpectResult(*this, TEXT("Add sword"), Inv.AddItem(Catalog, SwordItem, 1), EDAInventoryResult::NotEnoughSpace);
	ExpectUnchanged(*this, TEXT("Add sword"), Inv, Before);
	ExpectResult(*this, TEXT("CanAdd 5 wood"), Inv.CanAddItem(Catalog, Wood, 5), EDAInventoryResult::Success);
	ExpectUnchanged(*this, TEXT("CanAdd is a query"), Inv, Before);

	ExpectResult(*this, TEXT("Add exactly the room left"), Inv.AddItem(Catalog, Wood, 5), EDAInventoryResult::Success);
	TestEqual(TEXT("Full"), Inv.CountItem(Wood), 20);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryAddBadInputTest, "DA.Gameplay.Inventory.Add.RejectsBadInput", TestFlags)
bool FDAInventoryAddBadInputTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	Catalog.AddItem(Wood, 10);

	FDAInventory Inv;
	Inv.Initialize(4);
	const FDAInventory Before = Inv;

	ExpectResult(*this, TEXT("Unknown item"), Inv.AddItem(Catalog, Missing, 1), EDAInventoryResult::UnknownItem);
	ExpectResult(*this, TEXT("None item"), Inv.AddItem(Catalog, NAME_None, 1), EDAInventoryResult::UnknownItem);
	ExpectResult(*this, TEXT("Zero count"), Inv.AddItem(Catalog, Wood, 0), EDAInventoryResult::InvalidCount);
	ExpectResult(*this, TEXT("Negative count"), Inv.AddItem(Catalog, Wood, -3), EDAInventoryResult::InvalidCount);
	ExpectResult(*this, TEXT("Huge count"), Inv.AddItem(Catalog, Wood, FDAInventory::MaxRequestCount + 1), EDAInventoryResult::InvalidCount);
	ExpectResult(*this, TEXT("Int max"), Inv.AddItem(Catalog, Wood, MAX_int32), EDAInventoryResult::InvalidCount);
	ExpectUnchanged(*this, TEXT("Bad adds"), Inv, Before);

	FDAInventory Clamped;
	Clamped.Initialize(FDAInventory::MaxSlotCount + 100, -5.f);
	TestEqual(TEXT("Slot count clamped"), Clamped.NumSlots(), FDAInventory::MaxSlotCount);
	TestEqual(TEXT("Negative weight limit clamped"), Clamped.MaxWeight, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryWeightTest, "DA.Gameplay.Inventory.Add.RespectsWeightLimit", TestFlags)
bool FDAInventoryWeightTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	Catalog.AddItem(Stone, 50, 2.f);

	FDAInventory Inv;
	Inv.Initialize(4, 10.f);

	ExpectResult(*this, TEXT("Add 5 stone (10 weight)"), Inv.AddItem(Catalog, Stone, 5), EDAInventoryResult::Success);
	TestEqual(TEXT("Total weight"), Inv.GetTotalWeight(Catalog), 10.f);

	const FDAInventory Before = Inv;
	ExpectResult(*this, TEXT("One more stone"), Inv.AddItem(Catalog, Stone, 1), EDAInventoryResult::OverWeight);
	ExpectUnchanged(*this, TEXT("Over weight"), Inv, Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryRemoveTest, "DA.Gameplay.Inventory.Remove.ByItemAndBySlot", TestFlags)
bool FDAInventoryRemoveTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	Catalog.AddItem(Wood, 10);

	FDAInventory Inv;
	Inv.Initialize(3);
	ExpectResult(*this, TEXT("Add 14"), Inv.AddItem(Catalog, Wood, 14), EDAInventoryResult::Success);

	ExpectResult(*this, TEXT("Remove 6"), Inv.RemoveItem(Wood, 6), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Last stack taken first"), Inv, 1, NAME_None, 0);
	ExpectSlot(*this, TEXT("Rest from first stack"), Inv, 0, Wood, 8);

	FDAInventory Before = Inv;
	ExpectResult(*this, TEXT("Remove more than held"), Inv.RemoveItem(Wood, 9), EDAInventoryResult::NotEnoughItems);
	ExpectResult(*this, TEXT("Remove zero"), Inv.RemoveItem(Wood, 0), EDAInventoryResult::InvalidCount);
	ExpectResult(*this, TEXT("Remove unknown"), Inv.RemoveItem(Missing, 1), EDAInventoryResult::NotEnoughItems);
	ExpectUnchanged(*this, TEXT("Bad removes"), Inv, Before);

	ExpectResult(*this, TEXT("Remove 3 from slot 0"), Inv.RemoveFromSlot(0, 3), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Slot 0 after"), Inv, 0, Wood, 5);

	Before = Inv;
	ExpectResult(*this, TEXT("Slot remove too many"), Inv.RemoveFromSlot(0, 6), EDAInventoryResult::NotEnoughItems);
	ExpectResult(*this, TEXT("Slot out of range"), Inv.RemoveFromSlot(9, 1), EDAInventoryResult::InvalidSlot);
	ExpectResult(*this, TEXT("Negative slot"), Inv.RemoveFromSlot(-1, 1), EDAInventoryResult::InvalidSlot);
	ExpectResult(*this, TEXT("Empty slot"), Inv.RemoveFromSlot(2, 1), EDAInventoryResult::NotEnoughItems);
	ExpectUnchanged(*this, TEXT("Bad slot removes"), Inv, Before);

	ExpectResult(*this, TEXT("Empty the slot"), Inv.RemoveFromSlot(0, 5), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Slot cleared"), Inv, 0, NAME_None, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryMoveSplitMergeTest, "DA.Gameplay.Inventory.Move.SplitAndMerge", TestFlags)
bool FDAInventoryMoveSplitMergeTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	Catalog.AddItem(Wood, 10);

	FDAInventory Inv;
	Inv.Initialize(3);
	ExpectResult(*this, TEXT("Add 10"), Inv.AddItem(Catalog, Wood, 10), EDAInventoryResult::Success);

	ExpectResult(*this, TEXT("Split 4"), Inv.MoveItem(Catalog, 0, 1, 4), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Split source"), Inv, 0, Wood, 6);
	ExpectSlot(*this, TEXT("Split target"), Inv, 1, Wood, 4);

	ExpectResult(*this, TEXT("Merge back"), Inv.MoveItem(Catalog, 1, 0, 4), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Merged"), Inv, 0, Wood, 10);
	ExpectSlot(*this, TEXT("Merge source emptied"), Inv, 1, NAME_None, 0);

	ExpectResult(*this, TEXT("Move whole stack"), Inv.MoveItem(Catalog, 0, 2, 10), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Moved from"), Inv, 0, NAME_None, 0);
	ExpectSlot(*this, TEXT("Moved to"), Inv, 2, Wood, 10);

	ExpectResult(*this, TEXT("Add 5"), Inv.AddItem(Catalog, Wood, 5), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("New stack in first empty slot"), Inv, 0, Wood, 5);

	const FDAInventory Before = Inv;
	ExpectResult(*this, TEXT("Merge over stack size"), Inv.MoveItem(Catalog, 0, 2, 5), EDAInventoryResult::NotEnoughSpace);
	ExpectUnchanged(*this, TEXT("Merge over stack size"), Inv, Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryMoveRejectTest, "DA.Gameplay.Inventory.Move.SwapAndRejectBadRequests", TestFlags)
bool FDAInventoryMoveRejectTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	Catalog.AddItem(Wood, 10);
	Catalog.AddItem(SwordItem, 1);

	FDAInventory Inv;
	Inv.Initialize(3);
	ExpectResult(*this, TEXT("Add wood"), Inv.AddItem(Catalog, Wood, 5), EDAInventoryResult::Success);
	ExpectResult(*this, TEXT("Add sword"), Inv.AddItem(Catalog, SwordItem, 1), EDAInventoryResult::Success);

	ExpectResult(*this, TEXT("Swap whole stacks"), Inv.MoveItem(Catalog, 0, 1, 5), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Swapped 0"), Inv, 0, SwordItem, 1);
	ExpectSlot(*this, TEXT("Swapped 1"), Inv, 1, Wood, 5);

	const FDAInventory Before = Inv;
	ExpectResult(*this, TEXT("Partial onto other item"), Inv.MoveItem(Catalog, 1, 0, 2), EDAInventoryResult::SlotOccupied);
	ExpectResult(*this, TEXT("Same slot"), Inv.MoveItem(Catalog, 0, 0, 1), EDAInventoryResult::InvalidSlot);
	ExpectResult(*this, TEXT("Negative source"), Inv.MoveItem(Catalog, -1, 0, 1), EDAInventoryResult::InvalidSlot);
	ExpectResult(*this, TEXT("Target out of range"), Inv.MoveItem(Catalog, 0, 99, 1), EDAInventoryResult::InvalidSlot);
	ExpectResult(*this, TEXT("More than source holds"), Inv.MoveItem(Catalog, 1, 2, 6), EDAInventoryResult::NotEnoughItems);
	ExpectResult(*this, TEXT("Empty source"), Inv.MoveItem(Catalog, 2, 0, 1), EDAInventoryResult::NotEnoughItems);
	ExpectResult(*this, TEXT("Zero count"), Inv.MoveItem(Catalog, 1, 2, 0), EDAInventoryResult::InvalidCount);
	ExpectResult(*this, TEXT("Negative count"), Inv.MoveItem(Catalog, 1, 2, -5), EDAInventoryResult::InvalidCount);
	ExpectUnchanged(*this, TEXT("Bad moves"), Inv, Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryCraftTest, "DA.Gameplay.Inventory.Craft.ConsumesAndProduces", TestFlags)
bool FDAInventoryCraftTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	Catalog.AddItem(Ore, 20);
	Catalog.AddItem(Ingot, 10);
	const UDARecipeDefinition* Smelt = Catalog.AddRecipe(TEXT("Recipe_SmeltIron"), { FDAItemAmount(Ore, 2) }, { FDAItemAmount(Ingot, 1) });

	FDAInventory Inv;
	Inv.Initialize(2);
	ExpectResult(*this, TEXT("Add ore"), Inv.AddItem(Catalog, Ore, 5), EDAInventoryResult::Success);

	ExpectResult(*this, TEXT("Craft 1"), Inv.Craft(Catalog, *Smelt), EDAInventoryResult::Success);
	TestEqual(TEXT("Ore after 1"), Inv.CountItem(Ore), 3);
	TestEqual(TEXT("Ingot after 1"), Inv.CountItem(Ingot), 1);

	ExpectResult(*this, TEXT("Craft 2"), Inv.Craft(Catalog, *Smelt), EDAInventoryResult::Success);
	TestEqual(TEXT("Ore after 2"), Inv.CountItem(Ore), 1);
	TestEqual(TEXT("Ingot after 2"), Inv.CountItem(Ingot), 2);

	const FDAInventory Before = Inv;
	ExpectResult(*this, TEXT("CanCraft with missing input"), Inv.CanCraft(Catalog, *Smelt), EDAInventoryResult::NotEnoughItems);
	ExpectResult(*this, TEXT("Craft with missing input"), Inv.Craft(Catalog, *Smelt), EDAInventoryResult::NotEnoughItems);
	ExpectUnchanged(*this, TEXT("Missing input"), Inv, Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryCraftNoRoomTest, "DA.Gameplay.Inventory.Craft.ChecksRoomForOutputs", TestFlags)
bool FDAInventoryCraftNoRoomTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	Catalog.AddItem(Ore, 20);
	Catalog.AddItem(Ingot, 10);
	const UDARecipeDefinition* Smelt = Catalog.AddRecipe(TEXT("Recipe_SmeltIron"), { FDAItemAmount(Ore, 2) }, { FDAItemAmount(Ingot, 1) });
	const UDARecipeDefinition* BulkSmelt = Catalog.AddRecipe(TEXT("Recipe_BulkSmelt"), { FDAItemAmount(Ore, 20) }, { FDAItemAmount(Ingot, 3) });

	FDAInventory Inv;
	Inv.Initialize(1);
	ExpectResult(*this, TEXT("Fill with ore"), Inv.AddItem(Catalog, Ore, 20), EDAInventoryResult::Success);

	const FDAInventory Before = Inv;
	ExpectResult(*this, TEXT("No room for ingot"), Inv.Craft(Catalog, *Smelt), EDAInventoryResult::NotEnoughSpace);
	ExpectUnchanged(*this, TEXT("No room for ingot"), Inv, Before);

	ExpectResult(*this, TEXT("Inputs free the slot"), Inv.Craft(Catalog, *BulkSmelt), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Bulk result"), Inv, 0, Ingot, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryCraftBadRecipeTest, "DA.Gameplay.Inventory.Craft.RejectsBadRecipes", TestFlags)
bool FDAInventoryCraftBadRecipeTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	Catalog.AddItem(Ore, 20);

	FDAItemAmount WrongType;
	WrongType.Item = FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, Ore);
	WrongType.Count = 1;

	const UDARecipeDefinition* NoOutputs = Catalog.AddRecipe(TEXT("Recipe_NoOutputs"), { FDAItemAmount(Ore, 1) }, {});
	const UDARecipeDefinition* BadType = Catalog.AddRecipe(TEXT("Recipe_BadType"), { WrongType }, { FDAItemAmount(Ore, 1) });
	const UDARecipeDefinition* ZeroCount = Catalog.AddRecipe(TEXT("Recipe_ZeroCount"), { FDAItemAmount(Ore, 0) }, { FDAItemAmount(Ore, 1) });
	const UDARecipeDefinition* UnknownOutput = Catalog.AddRecipe(TEXT("Recipe_UnknownOutput"), { FDAItemAmount(Ore, 1) }, { FDAItemAmount(Missing, 1) });

	FDAInventory Inv;
	Inv.Initialize(2);
	ExpectResult(*this, TEXT("Add ore"), Inv.AddItem(Catalog, Ore, 5), EDAInventoryResult::Success);
	const FDAInventory Before = Inv;

	ExpectResult(*this, TEXT("No outputs"), Inv.Craft(Catalog, *NoOutputs), EDAInventoryResult::UnknownRecipe);
	ExpectResult(*this, TEXT("Input is not an item"), Inv.Craft(Catalog, *BadType), EDAInventoryResult::UnknownRecipe);
	ExpectResult(*this, TEXT("Zero input count"), Inv.Craft(Catalog, *ZeroCount), EDAInventoryResult::UnknownRecipe);
	ExpectResult(*this, TEXT("Unknown output"), Inv.Craft(Catalog, *UnknownOutput), EDAInventoryResult::UnknownItem);
	ExpectUnchanged(*this, TEXT("Bad recipes"), Inv, Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryExchangeTest, "DA.Gameplay.Inventory.Exchange.IsAtomic", TestFlags)
bool FDAInventoryExchangeTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;
	Catalog.AddItem(Ore, 20);
	Catalog.AddItem(Ingot, 10);

	FDAInventory Inv;
	Inv.Initialize(2);
	ExpectResult(*this, TEXT("Add ore"), Inv.AddItem(Catalog, Ore, 5), EDAInventoryResult::Success);
	const FDAInventory Before = Inv;

	const TArray<FDAItemAmount> DoubleOre = { FDAItemAmount(Ore, 3), FDAItemAmount(Ore, 3) };
	TestFalse(TEXT("HasItems sums duplicate entries"), Inv.HasItems(DoubleOre));
	ExpectResult(*this, TEXT("Duplicate inputs over what is held"), Inv.Exchange(Catalog, DoubleOre, { FDAItemAmount(Ingot, 1) }), EDAInventoryResult::NotEnoughItems);

	ExpectResult(*this, TEXT("Second add fails after first succeeds"),
		Inv.Exchange(Catalog, { FDAItemAmount(Ore, 3) }, { FDAItemAmount(Ingot, 1), FDAItemAmount(Missing, 1) }),
		EDAInventoryResult::UnknownItem);
	ExpectUnchanged(*this, TEXT("Failed exchanges"), Inv, Before);

	ExpectResult(*this, TEXT("Valid exchange"), Inv.Exchange(Catalog, { FDAItemAmount(Ore, 3) }, { FDAItemAmount(Ingot, 2) }), EDAInventoryResult::Success);
	TestEqual(TEXT("Ore after"), Inv.CountItem(Ore), 2);
	TestEqual(TEXT("Ingot after"), Inv.CountItem(Ingot), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAInventoryRetiredItemTest, "DA.Gameplay.Inventory.RetiredItemsCanOnlyBeRemoved", TestFlags)
bool FDAInventoryRetiredItemTest::RunTest(const FString& Parameters)
{
	FTestCatalog Catalog;

	// Simulates a saved inventory holding an item whose definition was later removed from the game.
	FDAInventory Inv;
	Inv.Initialize(2);
	Inv.Slots[0] = FDAInventorySlot(Missing, 3);

	const FDAInventory Before = Inv;
	ExpectResult(*this, TEXT("Cannot move retired item"), Inv.MoveItem(Catalog, 0, 1, 1), EDAInventoryResult::UnknownItem);
	ExpectUnchanged(*this, TEXT("Retired move"), Inv, Before);
	TestEqual(TEXT("Retired item weighs nothing"), Inv.GetTotalWeight(Catalog), 0.f);

	ExpectResult(*this, TEXT("Can discard retired item"), Inv.RemoveFromSlot(0, 3), EDAInventoryResult::Success);
	ExpectSlot(*this, TEXT("Discarded"), Inv, 0, NAME_None, 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
