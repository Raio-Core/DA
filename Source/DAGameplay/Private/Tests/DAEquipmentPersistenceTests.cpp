// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Worn gear must come back after a restart, in its slot and as worn as it was, and never be lost to a changed layout.
// No world is needed. Run: filter "DA.Gameplay.Equipment.Save".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/DAEquipment.h"
#include "Items/DAEquipmentPersistence.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Misc/Guid.h"
#include "Persistence/DAPersistenceSettings.h"
#include "Persistence/DASaveCodec.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

// The tests sit inside the namespace, not behind a using-directive, so a unity build cannot mix up helper names.
namespace DAEquipmentPersistenceTests
{
	constexpr EAutomationTestFlags GearSaveTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName Helm(TEXT("Item_GearSave_Helm"));
	const FName Sword(TEXT("Item_GearSave_Sword"));
	const FName Shield(TEXT("Item_GearSave_Shield"));
	const FName Ring(TEXT("Item_GearSave_Ring"));
	const FName Retired(TEXT("Item_GearSave_Retired")); // Not in the catalog.

	class FGearCatalog : public FDAItemCatalog
	{
	public:
		FGearCatalog()
		{
			Package.Reset(CreatePackage(*FString::Printf(TEXT("/Temp/DAGearSaveTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
			Package->SetFlags(RF_Transient);
			Add(Helm, DAEquipmentTags::Equip_Slot_Head, false);
			Add(Sword, DAEquipmentTags::Equip_Slot_MainHand, true);
			Add(Shield, DAEquipmentTags::Equip_Slot_OffHand, false);
			Add(Ring, DAEquipmentTags::Equip_Slot_Ring, false);
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override { return nullptr; }

	private:
		void Add(FName ItemId, const FGameplayTag& EquipSlot, bool bTether)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->EquipSlot = EquipSlot;
			Def->bTetherEligible = bTether;
			Def->MaxStack = 1;
			Def->Weight = 10.f;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
		}

		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
	};

	int32 SlotNamed(const FDAEquipmentLayout& Layout, const TCHAR* Name)
	{
		return Layout.Slots.IndexOfByPredicate([SlotName = FName(Name)](const FDAEquipmentSlotDefinition& Slot) { return Slot.SlotName == SlotName; });
	}

	void PutOn(FDAEquipment& Equipment, int32 Slot, FName ItemId, int32 Wear)
	{
		Equipment.Items[Slot] = ItemId;
		Equipment.SetWear(Slot, Wear);
	}

	/** Helm, sword, shield, second ring only, a retired item on the chest and a Tether blade. */
	FDAEquipment MakeWorn(const FDAEquipmentLayout& Layout)
	{
		FDAEquipment Worn;
		Worn.Initialize(Layout);
		PutOn(Worn, SlotNamed(Layout, TEXT("Head")), Helm, 0);
		PutOn(Worn, SlotNamed(Layout, TEXT("Chest")), Retired, 3);
		PutOn(Worn, SlotNamed(Layout, TEXT("MainHand")), Sword, 12);
		PutOn(Worn, SlotNamed(Layout, TEXT("OffHand")), Shield, 62);
		PutOn(Worn, SlotNamed(Layout, TEXT("Ring2")), Ring, 0);
		PutOn(Worn, SlotNamed(Layout, TEXT("Tether3")), Sword, 5);
		return Worn;
	}

	FDAInventory MakeBags(int32 NumSlots, float MaxWeight = 0.f)
	{
		FDAInventory Bags;
		Bags.Initialize(NumSlots, MaxWeight);
		return Bags;
	}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGearSaveRoundTripTest, "DA.Gameplay.Equipment.Save.ComesBackAsWorn", GearSaveTestFlags)
bool FDAGearSaveRoundTripTest::RunTest(const FString& Parameters)
{
	const FGearCatalog Catalog;
	const FDAEquipmentLayout Layout = FDAEquipmentLayout::MakeDefault();
	const FDAEquipment Worn = MakeWorn(Layout);

	// Through the real player record, next to bags with wear of their own.
	FDAPlayerSaveRecord Record;
	Record.PlayerKey = TEXT("steam_1");
	Record.Slots.Add(FDAInventorySlot(Shield, 1, 9));
	FDASaveSection& Section = Record.Sections.AddDefaulted_GetRef();
	Section.Id = DAEquipmentPersistence::PlayerSectionId;
	Section.Version = DAEquipmentPersistence::SectionVersion;
	DAEquipmentPersistence::Write(DAEquipmentPersistence::Capture(Worn, Layout, {}), Section.Data);

	FDASaveCodec Codec;
	FDAPlayerSaveRecord Loaded;
	FString Error;
	TestEqual(TEXT("The record loads"), Codec.DecodePlayer(Codec.EncodePlayer(Record), Loaded, Error), EDASaveLoadResult::Success);
	if (!TestEqual(TEXT("With one section"), Loaded.Sections.Num(), 1))
	{
		return false;
	}

	TArray<FDASavedGear> Gear;
	TestTrue(TEXT("The section reads"), DAEquipmentPersistence::Read(Loaded.Sections[0].Version, Loaded.Sections[0].Data, Gear, Error));
	FDAEquipment Restored;
	Restored.Initialize(Layout);
	FDAInventory Bags = MakeBags(2);
	Bags.Slots[0] = Loaded.Slots[0];
	const FDAInventory BagsBefore = Bags;
	TestTrue(TEXT("Restores"), DAEquipmentPersistence::Restore(Gear, Catalog, Layout, Restored, Bags, Error));
	TestTrue(TEXT("Every slot holds what it held, wear included"), Restored == Worn);
	TestTrue(TEXT("The bags are left alone"), Bags.Slots == BagsBefore.Slots);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGearSaveSwitchesTest, "DA.Gameplay.Equipment.Save.SlotSwitches", GearSaveTestFlags)
bool FDAGearSaveSwitchesTest::RunTest(const FString& Parameters)
{
	const FDAEquipmentLayout Layout = FDAEquipmentLayout::MakeDefault();
	const FDAEquipment Worn = MakeWorn(Layout);
	const int32 NumWorn = DAEquipmentPersistence::Capture(Worn, Layout, {}).Num();
	TestEqual(TEXT("With no switches everything worn is saved"), NumWorn, 6);

	const TMap<FName, bool> Switches = { { FName(TEXT("OffHand")), false }, { FName(TEXT("Head")), true } };
	const TArray<FDASavedGear> Gear = DAEquipmentPersistence::Capture(Worn, Layout, Switches);
	TestEqual(TEXT("Only the slot switched off is left out"), Gear.Num(), NumWorn - 1);
	TestFalse(TEXT("The shield"), Gear.ContainsByPredicate([](const FDASavedGear& Saved) { return Saved.ItemId == Shield; }));

	// The settings page lists every default slot, spelled as the layout spells it.
	const UDAPersistenceSettings* Defaults = NewObject<UDAPersistenceSettings>();
	for (const FDAEquipmentSlotDefinition& Slot : Layout.Slots)
	{
		TestTrue(FString::Printf(TEXT("%s has a switch"), *Slot.SlotName.ToString()), Defaults->SavedGearSlots.Contains(Slot.SlotName));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGearSaveChangedLayoutTest, "DA.Gameplay.Equipment.Save.ChangedLayoutLosesNothing", GearSaveTestFlags)
bool FDAGearSaveChangedLayoutTest::RunTest(const FString& Parameters)
{
	const FGearCatalog Catalog;
	const FDAEquipmentLayout OldLayout = FDAEquipmentLayout::MakeDefault();
	TArray<FDASavedGear> Gear = DAEquipmentPersistence::Capture(MakeWorn(OldLayout), OldLayout, {});
	FString Error;

	// The head slot is gone, so every index shifts, and the off hand now takes only neck pieces.
	FDAEquipmentLayout Layout = OldLayout;
	Layout.Slots.RemoveAt(SlotNamed(OldLayout, TEXT("Head")));
	const int32 OffHand = SlotNamed(Layout, TEXT("OffHand"));
	Layout.Slots[OffHand].AcceptedItemSlots = FGameplayTagContainer(DAEquipmentTags::Equip_Slot_Neck);

	FDAEquipment Restored;
	Restored.Initialize(Layout);
	FDAInventory Bags = MakeBags(3, /*MaxWeight*/ 1.f);
	TestTrue(TEXT("Restores"), DAEquipmentPersistence::Restore(Gear, Catalog, Layout, Restored, Bags, Error));
	TestEqual(TEXT("The sword is found by slot name"), Restored.GetItem(SlotNamed(Layout, TEXT("MainHand"))), Sword);
	TestEqual(TEXT("As worn as it was"), Restored.GetWear(SlotNamed(Layout, TEXT("MainHand"))), 12);
	TestEqual(TEXT("An unknown item keeps its slot"), Restored.GetItem(SlotNamed(Layout, TEXT("Chest"))), Retired);
	TestTrue(TEXT("The slot that no longer takes it is empty"), Restored.IsSlotEmpty(OffHand));
	TestTrue(TEXT("The helm is in the bags, whatever they weigh"), Bags.Slots.Contains(FDAInventorySlot(Helm, 1)));
	TestTrue(TEXT("So is the shield, still worn"), Bags.Slots.Contains(FDAInventorySlot(Shield, 1, 62)));
	TestEqual(TEXT("The weight limit is still there"), Bags.MaxWeight, 1.f);

	// Room for one: the helm has no slot and takes it, the shield stays in the slot it has.
	FDAInventory OneFree = MakeBags(1);
	TestTrue(TEXT("Restores with one free slot"), DAEquipmentPersistence::Restore(Gear, Catalog, Layout, Restored, OneFree, Error));
	TestTrue(TEXT("Helm in the bags"), OneFree.Slots[0] == FDAInventorySlot(Helm, 1));
	TestEqual(TEXT("Shield stays on"), Restored.GetItem(OffHand), Shield);
	TestEqual(TEXT("Still worn"), Restored.GetWear(OffHand), 62);

	// No room at all: refused, and nothing changes.
	FDAInventory Full = MakeBags(1);
	Full.Slots[0] = FDAInventorySlot(Ring, 1);
	const FDAInventory FullBefore = Full;
	const FDAEquipment WornBefore = Restored;
	Error.Reset();
	TestFalse(TEXT("Refused rather than lost"), DAEquipmentPersistence::Restore(Gear, Catalog, Layout, Restored, Full, Error));
	TestFalse(TEXT("With a reason"), Error.IsEmpty());
	TestTrue(TEXT("Nothing changed"), Full.Slots == FullBefore.Slots && Restored == WornBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGearSaveBadDataTest, "DA.Gameplay.Equipment.Save.RefusesBadData", GearSaveTestFlags)
bool FDAGearSaveBadDataTest::RunTest(const FString& Parameters)
{
	const FDAEquipmentLayout Layout = FDAEquipmentLayout::MakeDefault();
	const TArray<FDASavedGear> Good = DAEquipmentPersistence::Capture(MakeWorn(Layout), Layout, {});
	TArray<uint8> Data;
	DAEquipmentPersistence::Write(Good, Data);

	TArray<FDASavedGear> Out;
	FString Error;
	auto Refused = [&](uint32 Version, const TArray<uint8>& Bytes) { return !DAEquipmentPersistence::Read(Version, Bytes, Out, Error) && Out.IsEmpty(); };

	TestTrue(TEXT("Newer version"), Refused(DAEquipmentPersistence::SectionVersion + 1, Data));
	bool bAllCutsRefused = true;
	for (int32 Length = 0; Length < Data.Num(); ++Length)
	{
		bAllCutsRefused &= Refused(DAEquipmentPersistence::SectionVersion, TArray<uint8>(Data.GetData(), Length));
	}
	TestTrue(TEXT("Cut short anywhere"), bAllCutsRefused);
	TArray<uint8> Longer = Data;
	Longer.Add(0);
	TestTrue(TEXT("Trailing bytes"), Refused(DAEquipmentPersistence::SectionVersion, Longer));

	auto RefusedAfter = [&](TFunctionRef<void(TArray<FDASavedGear>&)> Damage)
	{
		TArray<FDASavedGear> Bad = Good;
		Damage(Bad);
		TArray<uint8> Bytes;
		DAEquipmentPersistence::Write(Bad, Bytes);
		return Refused(DAEquipmentPersistence::SectionVersion, Bytes);
	};
	TestTrue(TEXT("Negative wear"), RefusedAfter([](TArray<FDASavedGear>& Bad) { Bad[0].Wear = -1; }));
	TestTrue(TEXT("No item"), RefusedAfter([](TArray<FDASavedGear>& Bad) { Bad[0].ItemId = NAME_None; }));
	TestTrue(TEXT("Slot out of range"), RefusedAfter([](TArray<FDASavedGear>& Bad) { Bad[0].SlotIndex = 200; }));
	TestTrue(TEXT("Same slot twice"), RefusedAfter([](TArray<FDASavedGear>& Bad) { Bad[1].SlotIndex = Bad[0].SlotIndex; }));

	TestTrue(TEXT("The undamaged one reads"), DAEquipmentPersistence::Read(DAEquipmentPersistence::SectionVersion, Data, Out, Error));
	TestTrue(TEXT("As written"), Out == Good);
	return true;
}
}

#endif // WITH_DEV_AUTOMATION_TESTS
