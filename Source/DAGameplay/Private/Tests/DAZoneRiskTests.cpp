// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for zone risk tiers, death drops and loot rules. Everything here is plain data: no world, actor or
// network is needed, so these run in a second.
// Run: Window > Test Automation, filter "DA.Gameplay.ZoneRisk", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.ZoneRisk;Quit" -unattended -nullrhi -nosound
//
// Everything is qualified with DAZoneRiskTests:: (no using-directive) so this file is safe in a unity build
// next to the inventory and equipment tests, which have helpers with the same names.

#include "Misc/AutomationTest.h"
#include "Zones/DAZoneRiskVolume.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/DAEquipment.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Loot/DADeathDrop.h"
#include "Loot/DALootRules.h"
#include "Misc/Guid.h"
#include "NativeGameplayTags.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "Zones/DAZoneRiskTypes.h"
#include <limits>

namespace DAZoneRiskTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Test_QuestBound, "Item.Test.QuestBound");

	/** Serves transient item definitions, standing in for UDAItemCatalogSubsystem. */
	class FZoneTestCatalog : public FDAItemCatalog
	{
	public:
		FZoneTestCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DAZoneRiskTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
		}

		UDAItemDefinition* AddItem(FName ItemId, int32 MaxStack, const FGameplayTag& EquipSlot = FGameplayTag(), bool bTetherEligible = false, float Weight = 0.f)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->MaxStack = MaxStack;
			Def->EquipSlot = EquipSlot;
			Def->bTetherEligible = bTetherEligible;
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
	constexpr int32 ChestSlot = 1;
	constexpr int32 MainHandSlot = 2;
	constexpr int32 OffHandSlot = 3;
	constexpr int32 TetherA = 4;
	constexpr int32 TetherB = 5;
	constexpr int32 TetherC = 6;

	FDAEquipmentLayout MakeTestLayout()
	{
		FDAEquipmentLayout Layout;
		Layout.Slots.Emplace(FName(TEXT("Head")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot_Head), false, true);
		Layout.Slots.Emplace(FName(TEXT("Chest")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot_Chest), false, true);
		Layout.Slots.Emplace(FName(TEXT("MainHand")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot_MainHand), false, true);
		Layout.Slots.Emplace(FName(TEXT("OffHand")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot_OffHand), false, true);
		Layout.Slots.Emplace(FName(TEXT("TetherA")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot), true, false);
		Layout.Slots.Emplace(FName(TEXT("TetherB")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot), true, false);
		Layout.Slots.Emplace(FName(TEXT("TetherC")), FGameplayTagContainer(DAEquipmentTags::Equip_Slot), true, false);
		return Layout;
	}

	const FName Arrow(TEXT("Item_ZrTest_Arrow"));
	const FName Wood(TEXT("Item_ZrTest_Wood"));
	const FName Gem(TEXT("Item_ZrTest_Gem"));
	const FName Ring(TEXT("Item_ZrTest_Ring"));
	const FName Letter(TEXT("Item_ZrTest_SealedLetter"));
	const FName Anvil(TEXT("Item_ZrTest_Anvil"));
	const FName Helm(TEXT("Item_ZrTest_Helm"));
	const FName Mail(TEXT("Item_ZrTest_Mail"));
	const FName Sword(TEXT("Item_ZrTest_Sword"));
	const FName Shield(TEXT("Item_ZrTest_Shield"));
	const FName Heirloom(TEXT("Item_ZrTest_HeirloomBlade"));
	const FName Signet(TEXT("Item_ZrTest_Signet"));
	const FName Retired(TEXT("Item_ZrTest_NoLongerInCatalog"));

	/**
	 * The dying character used by most tests.
	 * Bag: 10 arrows, 5 wood, a spare sword, a gem, a ring (18 items in 5 stacks).
	 * Worn: helm, mail, sword, shield; Tether A heirloom blade, Tether B signet.
	 */
	struct FFixture
	{
		FZoneTestCatalog Catalog;
		FDAEquipmentLayout Layout = MakeTestLayout();
		FDAInventory Inventory;
		FDAEquipment Equipment;

		FFixture()
		{
			Catalog.AddItem(Arrow, 100);
			Catalog.AddItem(Wood, 20);
			Catalog.AddItem(Gem, 1);
			Catalog.AddItem(Ring, 1);
			Catalog.AddItem(Anvil, 1, FGameplayTag(), false, 50.f);
			UDAItemDefinition* LetterDef = Catalog.AddItem(Letter, 1);
			LetterDef->ItemTags.AddTag(TAG_Test_QuestBound);
			Catalog.AddItem(Helm, 1, DAEquipmentTags::Equip_Slot_Head);
			Catalog.AddItem(Mail, 1, DAEquipmentTags::Equip_Slot_Chest);
			Catalog.AddItem(Sword, 1, DAEquipmentTags::Equip_Slot_MainHand);
			Catalog.AddItem(Shield, 1, DAEquipmentTags::Equip_Slot_OffHand);
			Catalog.AddItem(Heirloom, 1, DAEquipmentTags::Equip_Slot_MainHand, true);
			Catalog.AddItem(Signet, 1, DAEquipmentTags::Equip_Slot_Ring, true);

			Inventory.Initialize(8);
			Inventory.Slots[0] = FDAInventorySlot(Arrow, 10);
			Inventory.Slots[1] = FDAInventorySlot(Wood, 5);
			Inventory.Slots[2] = FDAInventorySlot(Sword, 1);
			Inventory.Slots[3] = FDAInventorySlot(Gem, 1);
			Inventory.Slots[4] = FDAInventorySlot(Ring, 1);

			Equipment.Initialize(Layout);
			Equipment.Items[HeadSlot] = Helm;
			Equipment.Items[ChestSlot] = Mail;
			Equipment.Items[MainHandSlot] = Sword;
			Equipment.Items[OffHandSlot] = Shield;
			Equipment.Items[TetherA] = Heirloom;
			Equipment.Items[TetherB] = Signet;
		}

		FDADeathDropResult Drop(EDAZoneRiskTier Tier, const FDADeathDropRules& Rules, uint64 Seed = 1234) const
		{
			return FDADeathDrop::Compute(Catalog, Tier, Rules, Inventory, Layout, Equipment, Seed);
		}

		FDADeathDropResult Drop(EDAZoneRiskTier Tier, uint64 Seed = 1234) const
		{
			return Drop(Tier, FDADeathDropRules::MakeDefault(Tier), Seed);
		}
	};

	FDADeathDropRules PartialRules(float InventoryShare, float EquipmentShare)
	{
		FDADeathDropRules Rules = FDADeathDropRules::MakeDefault(EDAZoneRiskTier::Partial);
		Rules.InventoryDropShare = InventoryShare;
		Rules.EquipmentDropShare = EquipmentShare;
		return Rules;
	}

	int32 DroppedCountOf(const FDADeathDropResult& Result, FName ItemId)
	{
		int32 Total = 0;
		for (const FDADroppedStack& Stack : Result.Drops)
		{
			Total += Stack.ItemId == ItemId ? Stack.Count : 0;
		}
		return Total;
	}

	void ExpectTetherKept(FAutomationTestBase& Test, const TCHAR* What, const FFixture& F, const FDADeathDropResult& Result)
	{
		Test.TestEqual(*FString::Printf(TEXT("%s: Tether A kept"), What), Result.EquipmentAfter.GetItem(TetherA).ToString(), Heirloom.ToString());
		Test.TestEqual(*FString::Printf(TEXT("%s: Tether B kept"), What), Result.EquipmentAfter.GetItem(TetherB).ToString(), Signet.ToString());
		Test.TestTrue(*FString::Printf(TEXT("%s: Tether C still empty"), What), Result.EquipmentAfter.IsSlotEmpty(TetherC));
		for (const FDADroppedStack& Stack : Result.Drops)
		{
			Test.TestFalse(*FString::Printf(TEXT("%s: nothing dropped from a Tether slot"), What),
				Stack.bFromEquipment && F.Layout.IsTetherSlot(Stack.SourceSlot));
			Test.TestFalse(*FString::Printf(TEXT("%s: no Tether item dropped"), What), Stack.ItemId == Heirloom || Stack.ItemId == Signet);
		}
	}

	/** Every item is either still on the character or in the drops: nothing made, nothing lost. */
	void ExpectConserved(FAutomationTestBase& Test, const TCHAR* What, const FFixture& F, const FDADeathDropResult& Result)
	{
		const FName Everything[] = { Arrow, Wood, Gem, Ring, Letter, Anvil, Helm, Mail, Sword, Shield, Heirloom, Signet, Retired };
		for (const FName& ItemId : Everything)
		{
			int32 Before = F.Inventory.CountItem(ItemId);
			int32 After = Result.InventoryAfter.CountItem(ItemId);
			for (int32 Slot = 0; Slot < F.Equipment.NumSlots(); ++Slot)
			{
				Before += F.Equipment.GetItem(Slot) == ItemId ? 1 : 0;
				After += Result.EquipmentAfter.GetItem(Slot) == ItemId ? 1 : 0;
			}
			Test.TestEqual(*FString::Printf(TEXT("%s: %s conserved"), What, *ItemId.ToString()), After + DroppedCountOf(Result, ItemId), Before);
		}
		Test.TestEqual(*FString::Printf(TEXT("%s: inventory keeps its shape"), What), Result.InventoryAfter.NumSlots(), F.Inventory.NumSlots());
		Test.TestEqual(*FString::Printf(TEXT("%s: equipment keeps its shape"), What), Result.EquipmentAfter.NumSlots(), F.Equipment.NumSlots());
	}

	bool SameResult(const FDADeathDropResult& A, const FDADeathDropResult& B)
	{
		return A.Drops == B.Drops && A.InventoryAfter.Slots == B.InventoryAfter.Slots && A.EquipmentAfter == B.EquipmentAfter;
	}

	void ExpectLoot(FAutomationTestBase& Test, const TCHAR* What, EDALootResult Actual, EDALootResult Expected)
	{
		Test.TestEqual(What, UEnum::GetValueAsString(Actual), UEnum::GetValueAsString(Expected));
	}

	/** Someone alive, standing 2 m from the container, after the exclusive window, not victim or killer. */
	FDALootAccessContext MakeAllowedContext()
	{
		FDALootAccessContext Context;
		Context.bContainerExists = true;
		Context.bLooterHasBody = true;
		Context.bLooterAlive = true;
		Context.DistanceSquared = 200.0 * 200.0;
		Context.MaxRange = 300.0;
		Context.Now = 100.0;
		Context.ExclusiveUntil = 50.0;
		return Context;
	}
}

// ---- Tiers ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskSafeTest, "DA.Gameplay.ZoneRisk.Drops.SafeDropsNothing", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskSafeTest::RunTest(const FString& Parameters)
{
	namespace T = DAZoneRiskTests;
	T::FFixture F;

	const FDADeathDropResult Default = F.Drop(EDAZoneRiskTier::Safe);
	TestFalse(TEXT("Safe: no drops"), Default.HasDrops());
	TestTrue(TEXT("Safe: inventory untouched"), Default.InventoryAfter.Slots == F.Inventory.Slots);
	TestTrue(TEXT("Safe: equipment untouched"), Default.EquipmentAfter == F.Equipment);

	// Even a profile that (wrongly) sets full shares cannot make the heartland cost anything.
	const FDADeathDropResult Misconfigured = F.Drop(EDAZoneRiskTier::Safe, T::PartialRules(1.f, 1.f));
	TestFalse(TEXT("Safe with shares set: still no drops"), Misconfigured.HasDrops());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskFullTest, "DA.Gameplay.ZoneRisk.Drops.FullDropsEverythingButTether", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskFullTest::RunTest(const FString& Parameters)
{
	namespace T = DAZoneRiskTests;
	T::FFixture F;

	const FDADeathDropResult Result = F.Drop(EDAZoneRiskTier::Full);
	TestEqual(TEXT("Full: all 18 carried items drop"), Result.NumInventoryItemsDropped(), 18);
	TestEqual(TEXT("Full: all 4 worn non-Tether items drop"), Result.NumEquipmentItemsDropped(), 4);
	for (int32 Slot = 0; Slot < Result.InventoryAfter.NumSlots(); ++Slot)
	{
		TestTrue(*FString::Printf(TEXT("Full: bag slot %d empty"), Slot), Result.InventoryAfter.Slots[Slot].IsEmpty());
	}
	TestTrue(TEXT("Full: head empty"), Result.EquipmentAfter.IsSlotEmpty(T::HeadSlot));
	TestTrue(TEXT("Full: chest empty"), Result.EquipmentAfter.IsSlotEmpty(T::ChestSlot));
	TestTrue(TEXT("Full: main hand empty"), Result.EquipmentAfter.IsSlotEmpty(T::MainHandSlot));
	TestTrue(TEXT("Full: off hand empty"), Result.EquipmentAfter.IsSlotEmpty(T::OffHandSlot));
	T::ExpectTetherKept(*this, TEXT("Full"), F, Result);
	T::ExpectConserved(*this, TEXT("Full"), F, Result);

	// Shares are ignored in the wilds: a profile with low shares still drops everything.
	const FDADeathDropResult LowShares = F.Drop(EDAZoneRiskTier::Full, T::PartialRules(0.1f, 0.f));
	TestEqual(TEXT("Full with low shares: still 22 items"), LowShares.NumItemsDropped(), 22);

	// Drops list carried stacks in slot order with their whole counts, then worn items in slot order.
	if (TestEqual(TEXT("Full: 9 stacks"), Result.Drops.Num(), 9))
	{
		TestTrue(TEXT("Full: first drop is the arrows"), Result.Drops[0] == FDADroppedStack(false, 0, T::Arrow, 10));
		TestTrue(TEXT("Full: last drop is the shield"), Result.Drops[8] == FDADroppedStack(true, T::OffHandSlot, T::Shield, 1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskPartialTest, "DA.Gameplay.ZoneRisk.Drops.PartialDropsExactShare", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskPartialTest::RunTest(const FString& Parameters)
{
	namespace T = DAZoneRiskTests;
	T::FFixture F;

	// Half the bag: 18 items -> 9. Arrows always lose exactly 5 (10 * 0.5), wood 2 or 3, and the rest of the
	// 9 comes from single items picked by the seed. A quarter of 4 worn items -> 1.
	for (uint64 Seed = 1; Seed <= 40; ++Seed)
	{
		const FDADeathDropResult Result = F.Drop(EDAZoneRiskTier::Partial, T::PartialRules(0.5f, 0.25f), Seed);
		const FString What = FString::Printf(TEXT("Partial seed %llu"), Seed);
		TestEqual(*(What + TEXT(": 9 carried items drop")), Result.NumInventoryItemsDropped(), 9);
		TestEqual(*(What + TEXT(": arrows lose exactly half")), T::DroppedCountOf(Result, T::Arrow), 5);
		const int32 WoodDropped = T::DroppedCountOf(Result, T::Wood);
		TestTrue(*(What + TEXT(": wood loses 2 or 3")), WoodDropped == 2 || WoodDropped == 3);
		TestEqual(*(What + TEXT(": 1 worn item drops")), Result.NumEquipmentItemsDropped(), 1);
		T::ExpectTetherKept(*this, *What, F, Result);
		T::ExpectConserved(*this, *What, F, Result);
	}

	// Zero shares: a borderland profile tuned to drop nothing drops nothing.
	TestFalse(TEXT("Partial 0/0: no drops"), F.Drop(EDAZoneRiskTier::Partial, T::PartialRules(0.f, 0.f)).HasDrops());

	// Gear only, the bag is kept.
	const FDADeathDropResult GearOnly = F.Drop(EDAZoneRiskTier::Partial, T::PartialRules(0.f, 1.f));
	TestEqual(TEXT("Partial gear only: bag kept"), GearOnly.NumInventoryItemsDropped(), 0);
	TestEqual(TEXT("Partial gear only: all 4 worn non-Tether items"), GearOnly.NumEquipmentItemsDropped(), 4);
	T::ExpectTetherKept(*this, TEXT("Partial gear only"), F, GearOnly);

	// Rounding is half up on the total: 18 * 0.25 = 4.5 -> 5.
	const FDADeathDropResult Quarter = F.Drop(EDAZoneRiskTier::Partial, T::PartialRules(0.25f, 0.f));
	TestEqual(TEXT("Partial 25%: 5 of 18 items"), Quarter.NumInventoryItemsDropped(), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskDeterminismTest, "DA.Gameplay.ZoneRisk.Drops.SameSeedSameDrops", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskDeterminismTest::RunTest(const FString& Parameters)
{
	namespace T = DAZoneRiskTests;
	T::FFixture F;
	const FDADeathDropRules Rules = T::PartialRules(0.5f, 0.5f);

	const FDADeathDropResult First = F.Drop(EDAZoneRiskTier::Partial, Rules, 0xC0FFEEull);
	const FDADeathDropResult Second = F.Drop(EDAZoneRiskTier::Partial, Rules, 0xC0FFEEull);
	TestTrue(TEXT("Same seed: identical result"), T::SameResult(First, Second));

	// Different seeds change which single items go, never how many.
	int32 DifferentOutcomes = 0;
	for (uint64 Seed = 1; Seed <= 32; ++Seed)
	{
		const FDADeathDropResult Other = F.Drop(EDAZoneRiskTier::Partial, Rules, Seed);
		TestEqual(*FString::Printf(TEXT("Seed %llu: same number of items"), Seed), Other.NumItemsDropped(), First.NumItemsDropped());
		DifferentOutcomes += T::SameResult(First, Other) ? 0 : 1;
	}
	TestTrue(TEXT("Seeds actually vary which items drop"), DifferentOutcomes > 0);

	// The generator itself is fixed: these values must never change, or old logged seeds stop replaying.
	FDADropRandom Random(0);
	TestTrue(TEXT("SplitMix64(0) first value"), Random.Next() == 0xE220A8397B1DCDAFull);
	TestTrue(TEXT("SplitMix64(0) second value"), Random.Next() == 0x6E789E6AA1B965F4ull);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskTetherTest, "DA.Gameplay.ZoneRisk.Drops.TetherNeverDrops", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskTetherTest::RunTest(const FString& Parameters)
{
	namespace T = DAZoneRiskTests;
	T::FFixture F;

	const EDAZoneRiskTier Tiers[] = { EDAZoneRiskTier::Safe, EDAZoneRiskTier::Partial, EDAZoneRiskTier::Full };
	for (const EDAZoneRiskTier Tier : Tiers)
	{
		for (uint64 Seed = 1; Seed <= 16; ++Seed)
		{
			const FDADeathDropResult Result = F.Drop(Tier, T::PartialRules(1.f, 1.f), Seed);
			T::ExpectTetherKept(*this, *FString::Printf(TEXT("%s seed %llu"), *UEnum::GetValueAsString(Tier), Seed), F, Result);
		}
	}

	// A Tether-eligible item carried in the bag is not protected: only the slot is.
	F.Inventory.Slots[5] = FDAInventorySlot(T::Heirloom, 1);
	F.Equipment.Items[T::TetherA] = NAME_None;
	const FDADeathDropResult Result = F.Drop(EDAZoneRiskTier::Full);
	TestEqual(TEXT("Tether-eligible item in the bag drops in the wilds"), T::DroppedCountOf(Result, T::Heirloom), 1);
	TestEqual(TEXT("Signet in Tether B still kept"), Result.EquipmentAfter.GetItem(T::TetherB).ToString(), T::Signet.ToString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskExemptTest, "DA.Gameplay.ZoneRisk.Drops.ExemptAndUnknownItemsStay", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskExemptTest::RunTest(const FString& Parameters)
{
	namespace T = DAZoneRiskTests;
	T::FFixture F;
	F.Inventory.Slots[5] = FDAInventorySlot(T::Letter, 1);
	F.Inventory.Slots[6] = FDAInventorySlot(T::Retired, 3);
	F.Equipment.Items[T::HeadSlot] = T::Retired;

	FDADeathDropRules Rules = FDADeathDropRules::MakeDefault(EDAZoneRiskTier::Full);
	Rules.ExemptItemTags.AddTag(T::TAG_Test_QuestBound);
	const FDADeathDropResult Result = F.Drop(EDAZoneRiskTier::Full, Rules);

	TestEqual(TEXT("Exempt letter kept"), Result.InventoryAfter.CountItem(T::Letter), 1);
	TestEqual(TEXT("Unknown items in the bag kept"), Result.InventoryAfter.CountItem(T::Retired), 3);
	TestEqual(TEXT("Unknown worn item kept"), Result.EquipmentAfter.GetItem(T::HeadSlot).ToString(), T::Retired.ToString());
	TestEqual(TEXT("Everything else in the bag dropped"), Result.NumInventoryItemsDropped(), 18);
	TestEqual(TEXT("Other worn items dropped"), Result.NumEquipmentItemsDropped(), 3);
	T::ExpectConserved(*this, TEXT("Exempt"), F, Result);

	// Without the exemption the letter drops like anything else.
	const FDADeathDropResult NoExempt = F.Drop(EDAZoneRiskTier::Full);
	TestEqual(TEXT("Letter drops when not exempt"), T::DroppedCountOf(NoExempt, T::Letter), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskMismatchTest, "DA.Gameplay.ZoneRisk.Drops.MismatchedEquipmentIsLeftAlone", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskMismatchTest::RunTest(const FString& Parameters)
{
	namespace T = DAZoneRiskTests;
	T::FFixture F;
	F.Equipment.Items.SetNum(3);

	const FDADeathDropResult Result = F.Drop(EDAZoneRiskTier::Full);
	TestEqual(TEXT("No worn items dropped from equipment that does not match the layout"), Result.NumEquipmentItemsDropped(), 0);
	TestTrue(TEXT("Equipment untouched"), Result.EquipmentAfter == F.Equipment);
	TestEqual(TEXT("Bag still drops"), Result.NumInventoryItemsDropped(), 18);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskShareMathTest, "DA.Gameplay.ZoneRisk.Rules.ShareMathIsExact", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskShareMathTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Share 0"), FDADeathDropRules::ShareToBasisPoints(0.f), 0);
	TestEqual(TEXT("Share negative"), FDADeathDropRules::ShareToBasisPoints(-0.5f), 0);
	TestEqual(TEXT("Share NaN"), FDADeathDropRules::ShareToBasisPoints(std::numeric_limits<float>::quiet_NaN()), 0);
	TestEqual(TEXT("Share 1/3"), FDADeathDropRules::ShareToBasisPoints(1.f / 3.f), 3333);
	TestEqual(TEXT("Share 1"), FDADeathDropRules::ShareToBasisPoints(1.f), 10000);
	TestEqual(TEXT("Share above 1"), FDADeathDropRules::ShareToBasisPoints(7.f), 10000);

	TestEqual(TEXT("Half of 3 rounds up"), FDADeathDrop::ShareOf(3, 5000), static_cast<int64>(2));
	TestEqual(TEXT("A third of 3"), FDADeathDrop::ShareOf(3, 3333), static_cast<int64>(1));
	TestEqual(TEXT("All of a huge stack"), FDADeathDrop::ShareOf(512000000, 10000), static_cast<int64>(512000000));
	TestEqual(TEXT("Nothing of anything"), FDADeathDrop::ShareOf(99, 0), static_cast<int64>(0));
	TestEqual(TEXT("Out-of-range basis points clamp"), FDADeathDrop::ShareOf(10, 50000), static_cast<int64>(10));

	const FDADeathDropRules Partial = FDADeathDropRules::MakeDefault(EDAZoneRiskTier::Partial);
	TestEqual(TEXT("Safe drops 0 bp"), Partial.GetInventoryDropBasisPoints(EDAZoneRiskTier::Safe), 0);
	TestEqual(TEXT("Full drops all bp"), Partial.GetEquipmentDropBasisPoints(EDAZoneRiskTier::Full), 10000);
	TestEqual(TEXT("Partial default bag share"), Partial.GetInventoryDropBasisPoints(EDAZoneRiskTier::Partial), 5000);
	TestEqual(TEXT("Partial default gear share"), Partial.GetEquipmentDropBasisPoints(EDAZoneRiskTier::Partial), 2500);
	return true;
}

// ---- Zones ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskResolverTest, "DA.Gameplay.ZoneRisk.Zones.PriorityThenRiskierTier", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskResolverTest::RunTest(const FString& Parameters)
{
	auto Make = [](EDAZoneRiskTier Tier, int32 Priority)
	{
		FDAZoneCandidate Candidate;
		Candidate.Tier = Tier;
		Candidate.Priority = Priority;
		return Candidate;
	};

	TestEqual(TEXT("No zones: none picked (world default applies)"), FDAZoneResolver::PickZone(TConstArrayView<FDAZoneCandidate>()), static_cast<int32>(INDEX_NONE));

	const FDAZoneCandidate TownInWilds[] = { Make(EDAZoneRiskTier::Full, 0), Make(EDAZoneRiskTier::Safe, 10) };
	TestEqual(TEXT("Town (priority 10) beats wilds (0)"), FDAZoneResolver::PickZone(TownInWilds), 1);

	const FDAZoneCandidate Tied[] = { Make(EDAZoneRiskTier::Partial, 5), Make(EDAZoneRiskTier::Full, 5), Make(EDAZoneRiskTier::Safe, 5) };
	TestEqual(TEXT("Equal priority: riskier tier wins"), FDAZoneResolver::PickZone(Tied), 1);

	const FDAZoneCandidate Same[] = { Make(EDAZoneRiskTier::Partial, 1), Make(EDAZoneRiskTier::Partial, 1) };
	TestEqual(TEXT("Full tie: first wins"), FDAZoneResolver::PickZone(Same), 0);
	return true;
}

// ---- Loot requests ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskLootAccessTest, "DA.Gameplay.ZoneRisk.Loot.RejectsBadRequests", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskLootAccessTest::RunTest(const FString& Parameters)
{
	namespace T = DAZoneRiskTests;

	T::ExpectLoot(*this, TEXT("Allowed"), FDALootRules::CheckAccess(T::MakeAllowedContext()), EDALootResult::Success);

	FDALootAccessContext Context = T::MakeAllowedContext();
	Context.bContainerExists = false;
	T::ExpectLoot(*this, TEXT("Container gone"), FDALootRules::CheckAccess(Context), EDALootResult::NoContainer);

	Context = T::MakeAllowedContext();
	Context.bLooterHasBody = false;
	T::ExpectLoot(*this, TEXT("No body"), FDALootRules::CheckAccess(Context), EDALootResult::OutOfRange);

	Context = T::MakeAllowedContext();
	Context.bLooterAlive = false;
	T::ExpectLoot(*this, TEXT("Dead looter"), FDALootRules::CheckAccess(Context), EDALootResult::LooterDead);

	Context = T::MakeAllowedContext();
	Context.DistanceSquared = 301.0 * 301.0;
	T::ExpectLoot(*this, TEXT("Too far"), FDALootRules::CheckAccess(Context), EDALootResult::OutOfRange);

	Context = T::MakeAllowedContext();
	Context.DistanceSquared = 300.0 * 300.0;
	T::ExpectLoot(*this, TEXT("Exactly at range"), FDALootRules::CheckAccess(Context), EDALootResult::Success);

	Context = T::MakeAllowedContext();
	Context.DistanceSquared = std::numeric_limits<double>::quiet_NaN();
	T::ExpectLoot(*this, TEXT("NaN distance"), FDALootRules::CheckAccess(Context), EDALootResult::OutOfRange);

	// Exclusive window: only the victim and killer.
	Context = T::MakeAllowedContext();
	Context.ExclusiveUntil = 160.0;
	T::ExpectLoot(*this, TEXT("Stranger during window"), FDALootRules::CheckAccess(Context), EDALootResult::NotAllowedYet);
	Context.bLooterIsVictim = true;
	T::ExpectLoot(*this, TEXT("Victim during window"), FDALootRules::CheckAccess(Context), EDALootResult::Success);
	Context.bLooterIsVictim = false;
	Context.bLooterIsKiller = true;
	T::ExpectLoot(*this, TEXT("Killer during window"), FDALootRules::CheckAccess(Context), EDALootResult::Success);
	Context.bLooterIsKiller = false;
	Context.Now = 160.0;
	T::ExpectLoot(*this, TEXT("Stranger once the window ends"), FDALootRules::CheckAccess(Context), EDALootResult::Success);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskTakeSlotTest, "DA.Gameplay.ZoneRisk.Loot.TakeIsAllOrNothing", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskTakeSlotTest::RunTest(const FString& Parameters)
{
	namespace T = DAZoneRiskTests;
	T::FFixture F;

	FDAInventory Container;
	Container.Initialize(3);
	Container.Slots[0] = FDAInventorySlot(T::Arrow, 30);
	Container.Slots[1] = FDAInventorySlot(T::Anvil, 1);
	Container.Slots[2] = FDAInventorySlot(T::Sword, 1);

	FDAInventory Looter;
	Looter.Initialize(2, 60.f);
	Looter.Slots[0] = FDAInventorySlot(T::Anvil, 1);

	const FDAInventory ContainerBefore = Container;
	const FDAInventory LooterBefore = Looter;

	T::ExpectLoot(*this, TEXT("Slot -1"), FDALootRules::TakeSlot(F.Catalog, Container, Looter, -1), EDALootResult::InvalidSlot);
	T::ExpectLoot(*this, TEXT("Slot 3"), FDALootRules::TakeSlot(F.Catalog, Container, Looter, 3), EDALootResult::InvalidSlot);
	T::ExpectLoot(*this, TEXT("Second anvil is over weight"), FDALootRules::TakeSlot(F.Catalog, Container, Looter, 1), EDALootResult::OverWeight);
	TestTrue(TEXT("Refusals leave the container alone"), Container.Slots == ContainerBefore.Slots);
	TestTrue(TEXT("Refusals leave the looter alone"), Looter.Slots == LooterBefore.Slots);

	T::ExpectLoot(*this, TEXT("Arrows fit"), FDALootRules::TakeSlot(F.Catalog, Container, Looter, 0), EDALootResult::Success);
	TestEqual(TEXT("Looter has 30 arrows"), Looter.CountItem(T::Arrow), 30);
	TestTrue(TEXT("Container slot 0 emptied"), Container.Slots[0].IsEmpty());
	TestEqual(TEXT("Container keeps its slot count"), Container.NumSlots(), 3);
	T::ExpectLoot(*this, TEXT("Same slot again is empty"), FDALootRules::TakeSlot(F.Catalog, Container, Looter, 0), EDALootResult::EmptySlot);

	// The looter is now full (anvil + arrows), so the sword has nowhere to go.
	const FDAInventory LooterFull = Looter;
	T::ExpectLoot(*this, TEXT("No room for the sword"), FDALootRules::TakeSlot(F.Catalog, Container, Looter, 2), EDALootResult::NotEnoughSpace);
	TestTrue(TEXT("Full looter unchanged"), Looter.Slots == LooterFull.Slots);
	TestEqual(TEXT("Sword still in the container"), Container.CountItem(T::Sword), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskTakeAllTest, "DA.Gameplay.ZoneRisk.Loot.TakeAllTakesWhatFits", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskTakeAllTest::RunTest(const FString& Parameters)
{
	namespace T = DAZoneRiskTests;
	T::FFixture F;

	FDAInventory Container;
	Container.Initialize(3);
	Container.Slots[0] = FDAInventorySlot(T::Gem, 1);
	Container.Slots[2] = FDAInventorySlot(T::Ring, 1);

	FDAInventory Looter;
	Looter.Initialize(1);

	int32 Taken = 0;
	T::ExpectLoot(*this, TEXT("Take all with room for one"), FDALootRules::TakeAll(F.Catalog, Container, Looter, &Taken), EDALootResult::Success);
	TestEqual(TEXT("One stack taken"), Taken, 1);
	TestEqual(TEXT("Gem taken first"), Looter.CountItem(T::Gem), 1);
	TestEqual(TEXT("Ring left behind"), Container.CountItem(T::Ring), 1);

	T::ExpectLoot(*this, TEXT("Take all with no room"), FDALootRules::TakeAll(F.Catalog, Container, Looter, &Taken), EDALootResult::NotEnoughSpace);
	TestEqual(TEXT("Nothing taken"), Taken, 0);

	FDAInventory Empty;
	Empty.Initialize(2);
	T::ExpectLoot(*this, TEXT("Take all from an empty container"), FDALootRules::TakeAll(F.Catalog, Empty, Looter), EDALootResult::EmptySlot);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAZoneRiskVolumeFallbackBoundsTest, "DA.Gameplay.ZoneRisk.VolumeFallbackBounds", DAZoneRiskTests::TestFlags)
bool FDAZoneRiskVolumeFallbackBoundsTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("Test world created"), World);
	if (!World)
	{
		return false;
	}

	const FTransform Transform(FRotator::ZeroRotator, FVector(1000.f, 2000.f, 0.f));
	ADAZoneRiskVolume* Volume = World->SpawnActorDeferred<ADAZoneRiskVolume>(ADAZoneRiskVolume::StaticClass(), Transform);
	TestNotNull(TEXT("Zone risk volume spawned"), Volume);
	if (Volume)
	{
		Volume->Tier = EDAZoneRiskTier::Partial;
		Volume->Priority = 0;
		Volume->FallbackBoxHalfExtents = FVector(500.f, 500.f, 1000.f);
		Volume->FinishSpawning(Transform);

		TestTrue(TEXT("Center point is encompassed"), Volume->ContainsPoint(FVector(1000.f, 2000.f, 0.f)));
		TestTrue(TEXT("Edge point is encompassed"), Volume->ContainsPoint(FVector(1500.f, 2500.f, 500.f)));
		TestFalse(TEXT("Outside point is not encompassed"), Volume->ContainsPoint(FVector(1600.f, 2000.f, 0.f)));

		const FBox Bounds = Volume->GetZoneBounds();
		TestTrue(TEXT("GetZoneBounds returns valid box"), Bounds.IsValid != 0);
		TestEqual(TEXT("Bounds center matches actor"), Bounds.GetCenter(), FVector(1000.f, 2000.f, 0.f));
		TestEqual(TEXT("Bounds extent matches FallbackBoxHalfExtents"), Bounds.GetExtent(), FVector(500.f, 500.f, 1000.f));
	}

	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
