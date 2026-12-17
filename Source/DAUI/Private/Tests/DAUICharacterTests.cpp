// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the screen helpers that need no world: coin text and parsing, and the slot choices the
// inventory and equipment screen makes for the player.
// Run: Window > Test Automation, filter "DA.UI", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.UI;Quit" -unattended -nullrhi -nosound
//
// Everything is qualified with DAUICharacterTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUICharacterLogic.h"
#include "DAUIFormat.h"
#include "Items/DAEquipment.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAUICharacterTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FString Pound(const TCHAR* Rest)
	{
		return FString::Printf(TEXT("%c%s"), TCHAR(0x00A3), Rest);
	}

	/** Serves transient item definitions, standing in for UDAItemCatalogSubsystem. */
	class FUICatalog : public FDAItemCatalog
	{
	public:
		FUICatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DAUICharacterTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
		}

		void AddItem(FName ItemId, const FGameplayTag& EquipSlot, bool bTetherEligible = false)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->EquipSlot = EquipSlot;
			Def->bTetherEligible = bTetherEligible;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override { return nullptr; }

	private:
		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
	};

	// Slots: Head, MainHand, then three Tether slots that take any gear.
	constexpr int32 HeadSlot = 0;
	constexpr int32 MainHandSlot = 1;
	constexpr int32 TetherA = 2;
	constexpr int32 TetherB = 3;

	FDAEquipmentLayout MakeLayout()
	{
		FDAEquipmentLayout Layout;
		Layout.Slots.Emplace(FName(TEXT("Head")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot_Head), false, true);
		Layout.Slots.Emplace(FName(TEXT("MainHand")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot_MainHand), false, true);
		Layout.Slots.Emplace(FName(TEXT("TetherA")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot), true, false);
		Layout.Slots.Emplace(FName(TEXT("TetherB")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot), true, false);
		Layout.Slots.Emplace(FName(TEXT("TetherC")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot), true, false);
		return Layout;
	}

	const FName Helm(TEXT("Item_UITest_Helm"));
	const FName Sword(TEXT("Item_UITest_Sword"));
	const FName Heirloom(TEXT("Item_UITest_Heirloom"));
	const FName Plain(TEXT("Item_UITest_Plain"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUICoinTextTest, "DA.UI.Format.CoinText", DAUICharacterTests::TestFlags)
bool FDAUICoinTextTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("zero"), DAUIFormat::Coins(0).ToString(), FString(TEXT("0d")));
	TestEqual(TEXT("pence"), DAUIFormat::Coins(5).ToString(), FString(TEXT("5d")));
	TestEqual(TEXT("one shilling"), DAUIFormat::Coins(12).ToString(), FString(TEXT("1s")));
	TestEqual(TEXT("one pound"), DAUIFormat::Coins(240).ToString(), DAUICharacterTests::Pound(TEXT("1")));
	TestEqual(TEXT("mixed"), DAUIFormat::Coins(240 + 4 * 12 + 2).ToString(), DAUICharacterTests::Pound(TEXT("1 4s 2d")));
	TestEqual(TEXT("negative"), DAUIFormat::Coins(-5).ToString(), FString(TEXT("-5d")));
	TestEqual(TEXT("negative shillings"), DAUIFormat::Coins(-24).ToString(), FString(TEXT("-2s")));
	// The purse cap must not overflow the formatting maths.
	TestTrue(TEXT("max purse formats"), !DAUIFormat::Coins(1000000000000000LL).IsEmpty());
	TestTrue(TEXT("int64 min formats"), !DAUIFormat::Coins(MIN_int64).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUICoinParseTest, "DA.UI.Format.ParseCoins", DAUICharacterTests::TestFlags)
bool FDAUICoinParseTest::RunTest(const FString& Parameters)
{
	int64 Out = -1;
	TestTrue(TEXT("bare number is pence"), DAUIFormat::ParseCoins(TEXT("250"), Out));
	TestEqual(TEXT("bare value"), Out, static_cast<int64>(250));
	TestTrue(TEXT("units"), DAUIFormat::ParseCoins(TEXT("3l 4s 2d"), Out));
	TestEqual(TEXT("units value"), Out, static_cast<int64>(3 * 240 + 4 * 12 + 2));
	TestTrue(TEXT("pound sign"), DAUIFormat::ParseCoins(DAUICharacterTests::Pound(TEXT("1 4s 2d")), Out));
	TestEqual(TEXT("pound sign value"), Out, static_cast<int64>(240 + 48 + 2));
	TestTrue(TEXT("any order, p for pence"), DAUIFormat::ParseCoins(TEXT("2p 1s"), Out));
	TestEqual(TEXT("any order value"), Out, static_cast<int64>(14));
	TestTrue(TEXT("round trip"), DAUIFormat::ParseCoins(DAUIFormat::Coins(123456).ToString(), Out));
	TestEqual(TEXT("round trip value"), Out, static_cast<int64>(123456));

	const TCHAR* Bad[] = { TEXT(""), TEXT("   "), TEXT("abc"), TEXT("12x"), TEXT("3 4"), TEXT("5s 3"), TEXT("s"), TEXT("-5"), TEXT("1.5"), TEXT("99999999999999999999") };
	for (const TCHAR* Text : Bad)
	{
		Out = -1;
		TestFalse(*FString::Printf(TEXT("rejects \"%s\""), Text), DAUIFormat::ParseCoins(Text, Out));
	}
	TestFalse(TEXT("over the purse cap"), DAUIFormat::ParseCoins(TEXT("1000000000000001"), Out));
	TestTrue(TEXT("at the purse cap"), DAUIFormat::ParseCoins(TEXT("1000000000000000"), Out));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUISlotChoiceTest, "DA.UI.Character.SlotChoices", DAUICharacterTests::TestFlags)
bool FDAUISlotChoiceTest::RunTest(const FString& Parameters)
{
	TArray<FDAInventorySlot> Slots = { FDAInventorySlot(FName(TEXT("A")), 3), FDAInventorySlot(), FDAInventorySlot() };
	TestEqual(TEXT("first empty bag slot"), DAUICharacterLogic::FindEmptyBagSlot(Slots), 1);
	Slots[1] = FDAInventorySlot(FName(TEXT("B")), 1);
	Slots[2] = FDAInventorySlot(FName(TEXT("C")), 1);
	TestEqual(TEXT("no empty bag slot"), DAUICharacterLogic::FindEmptyBagSlot(Slots), static_cast<int32>(INDEX_NONE));

	TestEqual(TEXT("cannot split 1"), DAUICharacterLogic::SplitCount(1), 0);
	TestEqual(TEXT("cannot split 0"), DAUICharacterLogic::SplitCount(0), 0);
	TestEqual(TEXT("split 2"), DAUICharacterLogic::SplitCount(2), 1);
	TestEqual(TEXT("split 5 rounds down"), DAUICharacterLogic::SplitCount(5), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIEquipChoiceTest, "DA.UI.Character.EquipSlotChoice", DAUICharacterTests::TestFlags)
bool FDAUIEquipChoiceTest::RunTest(const FString& Parameters)
{
	DAUICharacterTests::FUICatalog Catalog;
	Catalog.AddItem(DAUICharacterTests::Helm, DAEquipmentTags::Equip_Slot_Head);
	Catalog.AddItem(DAUICharacterTests::Sword, DAEquipmentTags::Equip_Slot_MainHand);
	Catalog.AddItem(DAUICharacterTests::Heirloom, DAEquipmentTags::Equip_Slot_MainHand, /*bTetherEligible*/ true);
	Catalog.AddItem(DAUICharacterTests::Plain, FGameplayTag());

	const FDAEquipmentLayout Layout = DAUICharacterTests::MakeLayout();
	FDAEquipment Equipment;
	Equipment.Initialize(Layout);

	TestEqual(TEXT("helm goes to head"), DAUICharacterLogic::FindEquipSlot(Catalog, Layout, Equipment, DAUICharacterTests::Helm), DAUICharacterTests::HeadSlot);
	TestEqual(TEXT("non-gear has no slot"), DAUICharacterLogic::FindEquipSlot(Catalog, Layout, Equipment, DAUICharacterTests::Plain), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("unknown item has no slot"), DAUICharacterLogic::FindEquipSlot(Catalog, Layout, Equipment, FName(TEXT("Nope"))), static_cast<int32>(INDEX_NONE));
	// A non-eligible sword never lands in a Tether slot, even with the main hand taken.
	Equipment.Items[DAUICharacterTests::MainHandSlot] = DAUICharacterTests::Sword;
	TestEqual(TEXT("occupied regular slot is swapped"), DAUICharacterLogic::FindEquipSlot(Catalog, Layout, Equipment, DAUICharacterTests::Sword), DAUICharacterTests::MainHandSlot);
	// Main hand taken: a Tether-eligible blade is worn (swapped) rather than only tethered.
	TestEqual(TEXT("regular slot preferred over Tether"), DAUICharacterLogic::FindEquipSlot(Catalog, Layout, Equipment, DAUICharacterTests::Heirloom), DAUICharacterTests::MainHandSlot);
	// The Tether button picks the first free Tether slot that accepts the item.
	TestEqual(TEXT("tether slot for eligible item"), DAUICharacterLogic::FindTetherSlot(Catalog, Layout, Equipment, DAUICharacterTests::Heirloom), DAUICharacterTests::TetherA);
	Equipment.Items[DAUICharacterTests::TetherA] = DAUICharacterTests::Heirloom;
	TestEqual(TEXT("next free Tether slot"), DAUICharacterLogic::FindTetherSlot(Catalog, Layout, Equipment, DAUICharacterTests::Heirloom), DAUICharacterTests::TetherB);
	TestEqual(TEXT("ineligible item has no Tether slot"), DAUICharacterLogic::FindTetherSlot(Catalog, Layout, Equipment, DAUICharacterTests::Sword), static_cast<int32>(INDEX_NONE));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
