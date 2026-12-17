// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the actor-free equipment rules: slot types, Tether eligibility, swaps with the inventory,
// and failed requests leaving both equipment and inventory untouched. No world or actor is needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Equipment", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Equipment;Quit" -unattended -nullrhi -nosound
//
// Everything here is qualified with DAEquipmentTests:: (no using-directive) so this file is safe in a unity
// build next to DAInventoryTests.cpp, which has helpers with the same names.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/DAEquipment.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAEquipmentTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Serves transient item definitions, standing in for UDAItemCatalogSubsystem. */
	class FEquipTestCatalog : public FDAItemCatalog
	{
	public:
		FEquipTestCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DAEquipmentTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
		}

		UDAItemDefinition* AddItem(FName ItemId, const FGameplayTag& EquipSlot, bool bTetherEligible = false, int32 MaxStack = 1, float Weight = 0.f)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->EquipSlot = EquipSlot;
			Def->bTetherEligible = bTetherEligible;
			Def->MaxStack = MaxStack;
			Def->Weight = Weight;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
			return Def;
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override
		{
			return nullptr;
		}

	private:
		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
	};

	// Slots in the test layout.
	constexpr int32 HeadSlot = 0;
	constexpr int32 MainHandSlot = 1;
	constexpr int32 TetherA = 2;
	constexpr int32 TetherB = 3;
	constexpr int32 TetherC = 4;

	/** Head, MainHand, then three Tether slots that take any gear. */
	FDAEquipmentLayout MakeTestLayout()
	{
		FDAEquipmentLayout Layout;
		Layout.Slots.Emplace(FName(TEXT("Head")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot_Head), false, true);
		Layout.Slots.Emplace(FName(TEXT("MainHand")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot_MainHand), false, true);
		Layout.Slots.Emplace(FName(TEXT("TetherA")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot), true, false);
		Layout.Slots.Emplace(FName(TEXT("TetherB")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot), true, false);
		Layout.Slots.Emplace(FName(TEXT("TetherC")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot), true, false);
		return Layout;
	}

	const FName Helm(TEXT("Item_EqTest_Helm"));
	const FName Hood(TEXT("Item_EqTest_Hood"));
	const FName Sword(TEXT("Item_EqTest_Sword"));
	const FName Heirloom(TEXT("Item_EqTest_HeirloomBlade"));
	const FName Wood(TEXT("Item_EqTest_Wood"));
	const FName Missing(TEXT("Item_EqTest_DoesNotExist"));

	/** Helm and Hood (head), Sword (main hand), Heirloom (main hand, Tether eligible), Wood (not gear, stacks to 20). */
	void AddStandardItems(FEquipTestCatalog& Catalog)
	{
		Catalog.AddItem(Helm, DAEquipmentTags::Equip_Slot_Head);
		Catalog.AddItem(Hood, DAEquipmentTags::Equip_Slot_Head);
		Catalog.AddItem(Sword, DAEquipmentTags::Equip_Slot_MainHand);
		Catalog.AddItem(Heirloom, DAEquipmentTags::Equip_Slot_MainHand, /*bTetherEligible*/ true);
		Catalog.AddItem(Wood, FGameplayTag(), false, 20);
	}

	void ExpectResult(FAutomationTestBase& Test, const TCHAR* What, EDAEquipmentResult Actual, EDAEquipmentResult Expected)
	{
		Test.TestEqual(What, UEnum::GetValueAsString(Actual), UEnum::GetValueAsString(Expected));
	}

	void ExpectEquipped(FAutomationTestBase& Test, const TCHAR* What, const FDAEquipment& Equipment, int32 SlotIndex, FName ItemId)
	{
		Test.TestEqual(*FString::Printf(TEXT("%s: equipment slot %d"), What, SlotIndex), Equipment.GetItem(SlotIndex).ToString(), ItemId.ToString());
	}

	void ExpectInventorySlot(FAutomationTestBase& Test, const TCHAR* What, const FDAInventory& Inventory, int32 SlotIndex, FName ItemId, int32 Count)
	{
		if (!Test.TestTrue(*FString::Printf(TEXT("%s: inventory slot %d exists"), What, SlotIndex), Inventory.IsValidSlot(SlotIndex)))
		{
			return;
		}
		const FDAInventorySlot& Slot = Inventory.Slots[SlotIndex];
		if (Count == 0)
		{
			Test.TestTrue(*FString::Printf(TEXT("%s: inventory slot %d is empty"), What, SlotIndex), Slot.IsEmpty());
			return;
		}
		Test.TestEqual(*FString::Printf(TEXT("%s: inventory slot %d item"), What, SlotIndex), Slot.ItemId.ToString(), ItemId.ToString());
		Test.TestEqual(*FString::Printf(TEXT("%s: inventory slot %d count"), What, SlotIndex), Slot.Count, Count);
	}

	void ExpectUnchanged(FAutomationTestBase& Test, const TCHAR* What, const FDAEquipment& Equipment, const FDAEquipment& EquipmentBefore,
		const FDAInventory& Inventory, const FDAInventory& InventoryBefore)
	{
		Test.TestTrue(*FString::Printf(TEXT("%s: equipment unchanged"), What), Equipment == EquipmentBefore);
		Test.TestTrue(*FString::Printf(TEXT("%s: inventory unchanged"), What), Inventory.Slots == InventoryBefore.Slots);
	}

	/** A catalog with the standard items, the test layout, empty equipment and a 4-slot inventory. */
	struct FFixture
	{
		FEquipTestCatalog Catalog;
		FDAEquipmentLayout Layout = MakeTestLayout();
		FDAEquipment Equipment;
		FDAInventory Inventory;

		explicit FFixture(int32 InventorySlots = 4, float MaxWeight = 0.f)
		{
			AddStandardItems(Catalog);
			Equipment.Initialize(Layout);
			Inventory.Initialize(InventorySlots, MaxWeight);
		}

		void Give(FName ItemId, int32 Count = 1)
		{
			const EDAInventoryResult Result = Inventory.AddItem(Catalog, ItemId, Count);
			check(Result == EDAInventoryResult::Success);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentEquipBasicTest, "DA.Gameplay.Equipment.Equip.MovesItemFromInventoryToMatchingSlot", DAEquipmentTests::TestFlags)
bool FDAEquipmentEquipBasicTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FFixture F;
	F.Give(T::Helm);

	T::ExpectResult(*this, TEXT("Equip helm"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::HeadSlot), EDAEquipmentResult::Success);
	T::ExpectEquipped(*this, TEXT("Helm worn"), F.Equipment, T::HeadSlot, T::Helm);
	T::ExpectInventorySlot(*this, TEXT("Helm left the bag"), F.Inventory, 0, NAME_None, 0);
	TestEqual(TEXT("No helm left in inventory"), F.Inventory.CountItem(T::Helm), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentSlotTypeTest, "DA.Gameplay.Equipment.Equip.RejectsWrongSlotTypeAndNonGear", DAEquipmentTests::TestFlags)
bool FDAEquipmentSlotTypeTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FFixture F;
	F.Give(T::Sword);
	F.Give(T::Wood, 5);

	const FDAEquipment EquipBefore = F.Equipment;
	const FDAInventory InvBefore = F.Inventory;

	T::ExpectResult(*this, TEXT("Sword on head"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::HeadSlot), EDAEquipmentResult::WrongSlotType);
	T::ExpectResult(*this, TEXT("Wood anywhere"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 1, T::MainHandSlot), EDAEquipmentResult::NotEquippable);
	T::ExpectResult(*this, TEXT("Wood in Tether"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 1, T::TetherA), EDAEquipmentResult::NotEquippable);
	T::ExpectUnchanged(*this, TEXT("Rejected equips"), F.Equipment, EquipBefore, F.Inventory, InvBefore);

	T::ExpectResult(*this, TEXT("CanItemGoInSlot: unknown item"), FDAEquipment::CanItemGoInSlot(F.Catalog, F.Layout, T::Missing, T::HeadSlot), EDAEquipmentResult::UnknownItem);
	T::ExpectResult(*this, TEXT("CanItemGoInSlot: None"), FDAEquipment::CanItemGoInSlot(F.Catalog, F.Layout, NAME_None, T::HeadSlot), EDAEquipmentResult::UnknownItem);
	T::ExpectResult(*this, TEXT("CanItemGoInSlot: bad slot"), FDAEquipment::CanItemGoInSlot(F.Catalog, F.Layout, T::Helm, 99), EDAEquipmentResult::InvalidSlot);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentTetherEligibilityTest, "DA.Gameplay.Equipment.Tether.OnlyEligibleItemsGoInTetherSlots", DAEquipmentTests::TestFlags)
bool FDAEquipmentTetherEligibilityTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FFixture F;
	F.Give(T::Sword);
	F.Give(T::Heirloom);

	const FDAEquipment EquipBefore = F.Equipment;
	const FDAInventory InvBefore = F.Inventory;
	T::ExpectResult(*this, TEXT("Plain sword into Tether"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::TetherA), EDAEquipmentResult::NotTetherEligible);
	T::ExpectUnchanged(*this, TEXT("Ineligible Tether"), F.Equipment, EquipBefore, F.Inventory, InvBefore);

	T::ExpectResult(*this, TEXT("Heirloom into Tether"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 1, T::TetherB), EDAEquipmentResult::Success);
	T::ExpectEquipped(*this, TEXT("Heirloom tethered"), F.Equipment, T::TetherB, T::Heirloom);

	// An eligible item still has to match a normal slot's type.
	T::ExpectResult(*this, TEXT("Heirloom fits main hand"), FDAEquipment::CanItemGoInSlot(F.Catalog, F.Layout, T::Heirloom, T::MainHandSlot), EDAEquipmentResult::Success);
	T::ExpectResult(*this, TEXT("Heirloom not on head"), FDAEquipment::CanItemGoInSlot(F.Catalog, F.Layout, T::Heirloom, T::HeadSlot), EDAEquipmentResult::WrongSlotType);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentBadIndicesTest, "DA.Gameplay.Equipment.Equip.RejectsBadIndicesAndEmptySlots", DAEquipmentTests::TestFlags)
bool FDAEquipmentBadIndicesTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FFixture F;
	F.Give(T::Helm);

	const FDAEquipment EquipBefore = F.Equipment;
	const FDAInventory InvBefore = F.Inventory;

	T::ExpectResult(*this, TEXT("Equip: inventory slot -1"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, -1, T::HeadSlot), EDAEquipmentResult::InvalidInventorySlot);
	T::ExpectResult(*this, TEXT("Equip: inventory slot 99"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 99, T::HeadSlot), EDAEquipmentResult::InvalidInventorySlot);
	T::ExpectResult(*this, TEXT("Equip: equip slot -1"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, -1), EDAEquipmentResult::InvalidSlot);
	T::ExpectResult(*this, TEXT("Equip: equip slot 99"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, 99), EDAEquipmentResult::InvalidSlot);
	T::ExpectResult(*this, TEXT("Equip: empty inventory slot"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 2, T::HeadSlot), EDAEquipmentResult::EmptySlot);
	T::ExpectResult(*this, TEXT("Unequip: empty slot"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, T::HeadSlot), EDAEquipmentResult::EmptySlot);
	T::ExpectResult(*this, TEXT("Unequip: slot 99"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, 99), EDAEquipmentResult::InvalidSlot);
	T::ExpectResult(*this, TEXT("Move: same slot"), F.Equipment.MoveEquipped(F.Catalog, F.Layout, T::HeadSlot, T::HeadSlot), EDAEquipmentResult::InvalidSlot);
	T::ExpectResult(*this, TEXT("Move: empty source"), F.Equipment.MoveEquipped(F.Catalog, F.Layout, T::HeadSlot, T::TetherA), EDAEquipmentResult::EmptySlot);
	T::ExpectUnchanged(*this, TEXT("Bad indices"), F.Equipment, EquipBefore, F.Inventory, InvBefore);

	// Equipment that does not match its layout refuses everything.
	FDAEquipment Wrong;
	Wrong.Items.SetNum(2);
	T::ExpectResult(*this, TEXT("Layout mismatch"), Wrong.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::HeadSlot), EDAEquipmentResult::InvalidSlot);
	TestTrue(TEXT("Layout mismatch: inventory unchanged"), F.Inventory.Slots == InvBefore.Slots);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentSwapTest, "DA.Gameplay.Equipment.Equip.SwapReturnsOldItemToInventory", DAEquipmentTests::TestFlags)
bool FDAEquipmentSwapTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FFixture F;
	F.Give(T::Helm);
	F.Give(T::Hood);
	T::ExpectResult(*this, TEXT("Equip helm"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::HeadSlot), EDAEquipmentResult::Success);

	// Hood is in slot 1; equipping it frees slot 1, so the helm goes back exactly there.
	T::ExpectResult(*this, TEXT("Equip hood over helm"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 1, T::HeadSlot), EDAEquipmentResult::Success);
	T::ExpectEquipped(*this, TEXT("Hood worn"), F.Equipment, T::HeadSlot, T::Hood);
	T::ExpectInventorySlot(*this, TEXT("Helm back in the freed slot"), F.Inventory, 1, T::Helm, 1);
	TestEqual(TEXT("One helm in inventory"), F.Inventory.CountItem(T::Helm), 1);
	TestEqual(TEXT("No hood in inventory"), F.Inventory.CountItem(T::Hood), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentSwapNoRoomTest, "DA.Gameplay.Equipment.Equip.SwapFailsCleanlyWithNoRoom", DAEquipmentTests::TestFlags)
bool FDAEquipmentSwapNoRoomTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	// Two slots. A stacking head item (two in one slot) means taking one leaves the slot occupied.
	T::FFixture F(2);
	const FName Circlet(TEXT("Item_EqTest_Circlet"));
	F.Catalog.AddItem(Circlet, DAEquipmentTags::Equip_Slot_Head, false, 5);
	F.Give(T::Helm);
	T::ExpectResult(*this, TEXT("Equip helm"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::HeadSlot), EDAEquipmentResult::Success);
	F.Give(Circlet, 2);
	F.Give(T::Wood, 20);

	const FDAEquipment EquipBefore = F.Equipment;
	const FDAInventory InvBefore = F.Inventory;
	T::ExpectResult(*this, TEXT("Equip circlet, helm has nowhere to go"),
		F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::HeadSlot), EDAEquipmentResult::NotEnoughSpace);
	T::ExpectUnchanged(*this, TEXT("Swap with no room"), F.Equipment, EquipBefore, F.Inventory, InvBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentUnequipTest, "DA.Gameplay.Equipment.Unequip.ToAnySlotOrChosenSlot", DAEquipmentTests::TestFlags)
bool FDAEquipmentUnequipTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FFixture F(3);
	F.Give(T::Helm);
	F.Give(T::Sword);
	T::ExpectResult(*this, TEXT("Equip helm"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::HeadSlot), EDAEquipmentResult::Success);
	T::ExpectResult(*this, TEXT("Equip sword"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 1, T::MainHandSlot), EDAEquipmentResult::Success);
	F.Give(T::Wood, 3); // lands in slot 0

	const FDAEquipment EquipBefore = F.Equipment;
	const FDAInventory InvBefore = F.Inventory;
	T::ExpectResult(*this, TEXT("Unequip helm onto wood"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, T::HeadSlot, 0), EDAEquipmentResult::SlotOccupied);
	T::ExpectResult(*this, TEXT("Unequip helm to slot 99"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, T::HeadSlot, 99), EDAEquipmentResult::InvalidInventorySlot);
	T::ExpectUnchanged(*this, TEXT("Rejected unequips"), F.Equipment, EquipBefore, F.Inventory, InvBefore);

	T::ExpectResult(*this, TEXT("Unequip helm to slot 2"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, T::HeadSlot, 2), EDAEquipmentResult::Success);
	T::ExpectInventorySlot(*this, TEXT("Helm in chosen slot"), F.Inventory, 2, T::Helm, 1);
	T::ExpectEquipped(*this, TEXT("Head empty"), F.Equipment, T::HeadSlot, NAME_None);

	T::ExpectResult(*this, TEXT("Unequip sword anywhere"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, T::MainHandSlot), EDAEquipmentResult::Success);
	T::ExpectInventorySlot(*this, TEXT("Sword in first free slot"), F.Inventory, 1, T::Sword, 1);

	// Put the helm back on, fill every slot, and try to take it off with nowhere to go.
	T::ExpectResult(*this, TEXT("Re-equip helm"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 2, T::HeadSlot), EDAEquipmentResult::Success);
	F.Give(T::Wood, 20);
	const FDAEquipment FullEquip = F.Equipment;
	const FDAInventory FullInv = F.Inventory;
	T::ExpectResult(*this, TEXT("Unequip into full inventory"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, T::HeadSlot), EDAEquipmentResult::NotEnoughSpace);
	T::ExpectUnchanged(*this, TEXT("Full inventory"), F.Equipment, FullEquip, F.Inventory, FullInv);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentWeightTest, "DA.Gameplay.Equipment.Unequip.RespectsInventoryWeight", DAEquipmentTests::TestFlags)
bool FDAEquipmentWeightTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FFixture F(4, /*MaxWeight*/ 10.f);
	const FName Plate(TEXT("Item_EqTest_PlateHelm"));
	const FName Stone(TEXT("Item_EqTest_Stone"));
	F.Catalog.AddItem(Plate, DAEquipmentTags::Equip_Slot_Head, false, 1, 6.f);
	F.Catalog.AddItem(Stone, FGameplayTag(), false, 10, 1.f);
	F.Give(Plate);
	T::ExpectResult(*this, TEXT("Equip plate"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::HeadSlot), EDAEquipmentResult::Success);
	F.Give(Stone, 5);

	const FDAEquipment EquipBefore = F.Equipment;
	const FDAInventory InvBefore = F.Inventory;
	T::ExpectResult(*this, TEXT("Unequip plate over weight"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, T::HeadSlot), EDAEquipmentResult::OverWeight);
	T::ExpectResult(*this, TEXT("Unequip plate to empty slot over weight"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, T::HeadSlot, 3), EDAEquipmentResult::OverWeight);
	T::ExpectUnchanged(*this, TEXT("Over weight"), F.Equipment, EquipBefore, F.Inventory, InvBefore);

	TestTrue(TEXT("Drop one stone"), F.Inventory.RemoveItem(Stone, 1) == EDAInventoryResult::Success);
	T::ExpectResult(*this, TEXT("Unequip plate at exactly the limit"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, T::HeadSlot), EDAEquipmentResult::Success);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentOverWeightSwapTest, "DA.Gameplay.Equipment.Equip.SwapThatLightensAnOverWeightBagIsAllowed", DAEquipmentTests::TestFlags)
bool FDAEquipmentOverWeightSwapTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FFixture F(4);
	const FName Plate(TEXT("Item_EqTest_PlateHelm"));
	const FName Cap(TEXT("Item_EqTest_LeatherCap"));
	const FName Stone(TEXT("Item_EqTest_Stone"));
	F.Catalog.AddItem(Plate, DAEquipmentTags::Equip_Slot_Head, false, 1, 6.f);
	F.Catalog.AddItem(Cap, DAEquipmentTags::Equip_Slot_Head, false, 1, 1.f);
	F.Catalog.AddItem(Stone, FGameplayTag(), false, 10, 1.f);
	F.Give(Cap);
	T::ExpectResult(*this, TEXT("Wear cap"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::HeadSlot), EDAEquipmentResult::Success);
	F.Give(Plate);     // slot 0, weight 6
	F.Give(Stone, 10); // slot 1, weight 10

	// The limit drops below what the bag already holds (16), e.g. a debuff or a tuning change.
	F.Inventory.MaxWeight = 10.f;

	// Wearing the plate swaps the cap (1) into the bag: 11 is still over 10, but lighter than 16, so it is allowed.
	T::ExpectResult(*this, TEXT("Swap plate for cap"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::HeadSlot), EDAEquipmentResult::Success);
	T::ExpectEquipped(*this, TEXT("Plate worn"), F.Equipment, T::HeadSlot, Plate);
	T::ExpectInventorySlot(*this, TEXT("Cap in the freed slot"), F.Inventory, 0, Cap, 1);

	// Taking the plate back off would make the bag heavier while over the limit: refused.
	const FDAEquipment EquipBefore = F.Equipment;
	const FDAInventory InvBefore = F.Inventory;
	T::ExpectResult(*this, TEXT("Unequip plate into over-weight bag"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, T::HeadSlot), EDAEquipmentResult::OverWeight);
	T::ExpectUnchanged(*this, TEXT("Heavier while over the limit"), F.Equipment, EquipBefore, F.Inventory, InvBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentMoveTest, "DA.Gameplay.Equipment.Move.BetweenSlotsChecksBothItems", DAEquipmentTests::TestFlags)
bool FDAEquipmentMoveTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FFixture F;
	F.Give(T::Sword);
	F.Give(T::Heirloom);
	T::ExpectResult(*this, TEXT("Equip sword"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::MainHandSlot), EDAEquipmentResult::Success);
	T::ExpectResult(*this, TEXT("Tether heirloom"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 1, T::TetherA), EDAEquipmentResult::Success);

	// Swapping would put the plain sword in a Tether slot.
	const FDAEquipment EquipBefore = F.Equipment;
	const FDAInventory InvBefore = F.Inventory;
	T::ExpectResult(*this, TEXT("Swap heirloom and sword"), F.Equipment.MoveEquipped(F.Catalog, F.Layout, T::TetherA, T::MainHandSlot), EDAEquipmentResult::NotTetherEligible);
	T::ExpectResult(*this, TEXT("Sword to Tether"), F.Equipment.MoveEquipped(F.Catalog, F.Layout, T::MainHandSlot, T::TetherB), EDAEquipmentResult::NotTetherEligible);
	T::ExpectResult(*this, TEXT("Sword to head"), F.Equipment.MoveEquipped(F.Catalog, F.Layout, T::MainHandSlot, T::HeadSlot), EDAEquipmentResult::WrongSlotType);
	T::ExpectUnchanged(*this, TEXT("Rejected moves"), F.Equipment, EquipBefore, F.Inventory, InvBefore);

	T::ExpectResult(*this, TEXT("Heirloom between Tether slots"), F.Equipment.MoveEquipped(F.Catalog, F.Layout, T::TetherA, T::TetherC), EDAEquipmentResult::Success);
	T::ExpectEquipped(*this, TEXT("Heirloom moved"), F.Equipment, T::TetherC, T::Heirloom);
	T::ExpectEquipped(*this, TEXT("TetherA empty"), F.Equipment, T::TetherA, NAME_None);

	// Unequip the sword, then the heirloom can move from Tether to main hand.
	T::ExpectResult(*this, TEXT("Unequip sword"), F.Equipment.UnequipToInventory(F.Catalog, F.Layout, F.Inventory, T::MainHandSlot), EDAEquipmentResult::Success);
	T::ExpectResult(*this, TEXT("Heirloom to main hand"), F.Equipment.MoveEquipped(F.Catalog, F.Layout, T::TetherC, T::MainHandSlot), EDAEquipmentResult::Success);
	T::ExpectEquipped(*this, TEXT("Heirloom in hand"), F.Equipment, T::MainHandSlot, T::Heirloom);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentProtectedTest, "DA.Gameplay.Equipment.Tether.ProtectedQueryListsOnlyTetherSlots", DAEquipmentTests::TestFlags)
bool FDAEquipmentProtectedTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FFixture F;
	F.Give(T::Helm);
	F.Give(T::Sword);
	F.Give(T::Heirloom);
	T::ExpectResult(*this, TEXT("Equip helm"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 0, T::HeadSlot), EDAEquipmentResult::Success);
	T::ExpectResult(*this, TEXT("Equip sword"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 1, T::MainHandSlot), EDAEquipmentResult::Success);
	T::ExpectResult(*this, TEXT("Tether heirloom"), F.Equipment.EquipFromInventory(F.Catalog, F.Layout, F.Inventory, 2, T::TetherB), EDAEquipmentResult::Success);

	TArray<FName> Protected;
	F.Equipment.GetProtectedItems(F.Layout, Protected);
	TestEqual(TEXT("One protected item"), Protected.Num(), 1);
	TestTrue(TEXT("Heirloom is protected"), Protected.Contains(T::Heirloom));

	TArray<int32> Unprotected;
	F.Equipment.GetUnprotectedOccupiedSlots(F.Layout, Unprotected);
	TestEqual(TEXT("Two unprotected slots"), Unprotected.Num(), 2);
	TestTrue(TEXT("Head can drop"), Unprotected.Contains(T::HeadSlot));
	TestTrue(TEXT("Main hand can drop"), Unprotected.Contains(T::MainHandSlot));

	for (int32 Index = 0; Index < F.Layout.NumSlots(); ++Index)
	{
		TestEqual(*FString::Printf(TEXT("Slot %d protected iff Tether"), Index), FDAEquipment::IsProtectedSlot(F.Layout, Index), F.Layout.IsTetherSlot(Index));
	}

	FName Removed;
	T::ExpectResult(*this, TEXT("Remove from head"), F.Equipment.RemoveFromSlot(T::HeadSlot, Removed), EDAEquipmentResult::Success);
	TestEqual(TEXT("Removed helm"), Removed.ToString(), T::Helm.ToString());
	T::ExpectResult(*this, TEXT("Remove from empty head"), F.Equipment.RemoveFromSlot(T::HeadSlot, Removed), EDAEquipmentResult::EmptySlot);
	TestTrue(TEXT("Nothing returned from empty slot"), Removed.IsNone());
	return true;
}

namespace DAEquipmentTests
{
	/** Active flags as text ("10100"), so a failure shows the whole picture. */
	FString ActiveString(const TArray<bool>& Active)
	{
		FString Out;
		for (int32 Index = 0; Index < Active.Num(); ++Index)
		{
			Out += Active[Index] ? TEXT("1") : TEXT("0");
		}
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentTetherStatsTest, "DA.Gameplay.Equipment.Tether.StatsOnlyStandInForEmptyRegularSlots", DAEquipmentTests::TestFlags)
bool FDAEquipmentTetherStatsTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FFixture F;
	const FName HeirloomHelm(TEXT("Item_EqTest_HeirloomHelm"));
	F.Catalog.AddItem(HeirloomHelm, DAEquipmentTags::Equip_Slot_Head, /*bTetherEligible*/ true);
	TArray<bool> Active;

	F.Equipment.GetStatActiveSlots(F.Catalog, F.Layout, Active);
	TestEqual(TEXT("Nothing worn, nothing active"), T::ActiveString(Active), FString(TEXT("00000")));

	// A Tether blade with the main hand empty counts as the worn weapon.
	F.Equipment.Items[T::TetherA] = T::Heirloom;
	F.Equipment.GetStatActiveSlots(F.Catalog, F.Layout, Active);
	TestEqual(TEXT("Tether blade stands in for the empty main hand"), T::ActiveString(Active), FString(TEXT("00100")));

	// With a sword in the main hand, the Tether blade is kept safe but adds no stats.
	F.Equipment.Items[T::MainHandSlot] = T::Sword;
	F.Equipment.GetStatActiveSlots(F.Catalog, F.Layout, Active);
	TestEqual(TEXT("Main hand worn: Tether blade grants nothing"), T::ActiveString(Active), FString(TEXT("01000")));

	// A Tether helm with no helm worn still counts, independently of the weapon.
	F.Equipment.Items[T::TetherB] = HeirloomHelm;
	F.Equipment.GetStatActiveSlots(F.Catalog, F.Layout, Active);
	TestEqual(TEXT("Tether helm stands in for the empty head"), T::ActiveString(Active), FString(TEXT("01010")));

	F.Equipment.Items[T::HeadSlot] = T::Helm;
	F.Equipment.GetStatActiveSlots(F.Catalog, F.Layout, Active);
	TestEqual(TEXT("Head worn: Tether helm grants nothing"), T::ActiveString(Active), FString(TEXT("11000")));

	// Two Tether blades and one empty main hand: only the earlier Tether slot counts.
	F.Equipment.Items[T::HeadSlot] = NAME_None;
	F.Equipment.Items[T::MainHandSlot] = NAME_None;
	F.Equipment.Items[T::TetherB] = NAME_None;
	const FName SecondHeirloom(TEXT("Item_EqTest_SecondHeirloom"));
	F.Catalog.AddItem(SecondHeirloom, DAEquipmentTags::Equip_Slot_MainHand, /*bTetherEligible*/ true);
	F.Equipment.Items[T::TetherC] = SecondHeirloom;
	F.Equipment.GetStatActiveSlots(F.Catalog, F.Layout, Active);
	TestEqual(TEXT("One empty main hand covers one Tether blade"), T::ActiveString(Active), FString(TEXT("00100")));

	// A retired item in a Tether slot grants nothing; a mismatched layout gives all false.
	F.Equipment.Items[T::TetherA] = T::Missing;
	F.Equipment.GetStatActiveSlots(F.Catalog, F.Layout, Active);
	TestEqual(TEXT("Retired Tether item skipped, next blade counts"), T::ActiveString(Active), FString(TEXT("00001")));

	FDAEquipment WrongSize;
	WrongSize.Items.Init(T::Sword, 2);
	WrongSize.GetStatActiveSlots(F.Catalog, F.Layout, Active);
	TestEqual(TEXT("Wrong-size equipment: one entry per item, all false"), T::ActiveString(Active), FString(TEXT("00")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentTetherMatchingTest, "DA.Gameplay.Equipment.Tether.StandInsUseEveryFittingEmptySlot", DAEquipmentTests::TestFlags)
bool FDAEquipmentTetherMatchingTest::RunTest(const FString& Parameters)
{
	namespace T = DAEquipmentTests;
	T::FEquipTestCatalog Catalog;
	const FName HeirloomHelm(TEXT("Item_EqTest_MatchHelm"));
	const FName HeirloomBlade(TEXT("Item_EqTest_MatchBlade"));
	Catalog.AddItem(HeirloomHelm, DAEquipmentTags::Equip_Slot_Head, true);
	Catalog.AddItem(HeirloomBlade, DAEquipmentTags::Equip_Slot_MainHand, true);

	// "Flex" takes a helm or a weapon and comes first; "HeadOnly" takes only a helm. Taking slots first come,
	// first served, the Tether helm would claim Flex and leave the blade with nothing.
	FGameplayTagContainer FlexAccepts;
	FlexAccepts.AddTag(DAEquipmentTags::Equip_Slot_Head);
	FlexAccepts.AddTag(DAEquipmentTags::Equip_Slot_MainHand);
	FDAEquipmentLayout Layout;
	Layout.Slots.Emplace(FName(TEXT("Flex")), FlexAccepts, false, true);
	Layout.Slots.Emplace(FName(TEXT("HeadOnly")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot_Head), false, true);
	Layout.Slots.Emplace(FName(TEXT("Tether1")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot), true, false);
	Layout.Slots.Emplace(FName(TEXT("Tether2")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot), true, false);

	FDAEquipment Equipment;
	Equipment.Initialize(Layout);
	Equipment.Items[2] = HeirloomHelm;
	Equipment.Items[3] = HeirloomBlade;

	TArray<bool> Active;
	Equipment.GetStatActiveSlots(Catalog, Layout, Active);
	TestEqual(TEXT("Helm takes HeadOnly, blade takes Flex, both count"), T::ActiveString(Active), FString(TEXT("0011")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEquipmentDefaultLayoutTest, "DA.Gameplay.Equipment.Layout.DefaultHasThreeHiddenTetherSlots", DAEquipmentTests::TestFlags)
bool FDAEquipmentDefaultLayoutTest::RunTest(const FString& Parameters)
{
	const FDAEquipmentLayout Layout = FDAEquipmentLayout::MakeDefault();
	TestEqual(TEXT("Three Tether slots"), Layout.NumTetherSlots(), FDAEquipmentLayout::ExpectedTetherSlots);
	TestEqual(TEXT("Design says three"), FDAEquipmentLayout::ExpectedTetherSlots, 3);
	for (const FDAEquipmentSlotDefinition& Slot : Layout.Slots)
	{
		TestFalse(*FString::Printf(TEXT("%s accepts something"), *Slot.SlotName.ToString()), Slot.AcceptedItemSlots.IsEmpty());
		if (Slot.bTether)
		{
			TestFalse(*FString::Printf(TEXT("%s hidden from others"), *Slot.SlotName.ToString()), Slot.bVisibleToOthers);
		}
	}

	FDAEquipment Equipment;
	Equipment.Initialize(Layout);
	TestTrue(TEXT("Equipment sized to layout"), Equipment.MatchesLayout(Layout));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
