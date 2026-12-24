// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// A maker's mark (who made it, where, how well) must be stamped once and then follow that one item everywhere.
// No world is needed, so the stamping inside UDAInventoryComponent::FinishCraft itself is checked in play.
// Run: filter "DA.Gameplay.Items.MakersMark".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Bank/DABankVault.h"
#include "Crafting/DACraftingSettings.h"
#include "Items/DAEquipment.h"
#include "Items/DAEquipmentPersistence.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemProvenance.h"
#include "Items/DARecipeDefinition.h"
#include "Loot/DADeathDrop.h"
#include "Loot/DALootRules.h"
#include "Misc/Guid.h"
#include "Persistence/DAPersistenceRules.h"
#include "Persistence/DASaveCodec.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

// The tests sit inside the namespace, not behind a using-directive, so a unity build cannot mix up helper names.
namespace DAMakersMarkTests
{
	constexpr EAutomationTestFlags MarkTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName Sword(TEXT("Item_MarkTest_Sword"));
	const FName Ingot(TEXT("Item_MarkTest_Ingot"));
	const FName Nails(TEXT("Item_MarkTest_Nails"));

	class FMarkCatalog : public FDAItemCatalog
	{
	public:
		FMarkCatalog()
		{
			Package.Reset(CreatePackage(*FString::Printf(TEXT("/Temp/DAMakersMarkTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
			Package->SetFlags(RF_Transient);
			Add(Sword, 1)->EquipSlot = DAEquipmentTags::Equip_Slot_MainHand;
			Add(Ingot, 20);
			Add(Nails, 50);

			// Two swords and some nails from three ingots.
			Recipe.Reset(NewObject<UDARecipeDefinition>(Package.Get(), TEXT("Recipe_MarkTest"), RF_Transient));
			Recipe->Inputs = { FDAItemAmount(Ingot, 3) };
			Recipe->Outputs = { FDAItemAmount(Sword, 2), FDAItemAmount(Nails, 5) };
		}

		const UDARecipeDefinition& GetRecipe() const { return *Recipe.Get(); }

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override
		{
			return RecipeId == Recipe->GetRecipeId() ? Recipe.Get() : nullptr;
		}

	private:
		UDAItemDefinition* Add(FName ItemId, int32 MaxStack)
		{
			UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Package.Get(), ItemId, RF_Transient);
			Def->MaxStack = MaxStack;
			Def->Weight = 1.f;
			Items.Add(ItemId, TStrongObjectPtr<UDAItemDefinition>(Def));
			return Def;
		}

		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
		TStrongObjectPtr<UDARecipeDefinition> Recipe;
	};

	FDAInventory MakeBag(int32 NumSlots)
	{
		FDAInventory Bag;
		Bag.Initialize(NumSlots, 0.f);
		return Bag;
	}

	FDAItemProvenance MakeMark(EDACraftQualityTier Quality)
	{
		return FDAItemProvenanceRules::MakeCraftStamp(TEXT("Edda"), TEXT("steam_1"), TEXT("Region_OldMill"), Quality, 1000);
	}

	FDAInventorySlot MarkedSword(const FDAItemProvenance& Mark, int32 Wear = 0)
	{
		FDAInventorySlot Slot(Sword, 1, Wear);
		Slot.Provenance = Mark;
		return Slot;
	}

	FDAProvenanceEvent MakePlunder(const TCHAR* Taker)
	{
		FDAProvenanceEvent Event;
		Event.Kind = EDAProvenanceEventKind::TakenFromFallen;
		Event.ActorName = Taker;
		Event.SubjectName = TEXT("Bram");
		Event.AtUnixSeconds = 2000;
		return Event;
	}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMakersMarkCraftTest, "DA.Gameplay.Items.MakersMark.StampedOnGearOnly", MarkTestFlags)
bool FDAMakersMarkCraftTest::RunTest(const FString& Parameters)
{
	const FMarkCatalog Catalog;
	const FDAItemProvenance Stamp = MakeMark(EDACraftQualityTier::Fine);

	FDAInventory Bag = MakeBag(4);
	Bag.AddItem(Catalog, Ingot, 6);
	TestEqual(TEXT("Crafts"), Bag.CraftWithProvenance(Catalog, Catalog.GetRecipe(), Stamp), EDAInventoryResult::Success);
	TestEqual(TEXT("Ingots spent"), Bag.CountItem(Ingot), 3);
	TestEqual(TEXT("Swords made"), Bag.CountItem(Sword), 2);
	TestEqual(TEXT("Nails made"), Bag.CountItem(Nails), 5);

	TArray<FDAItemProvenance> Marks;
	for (const FDAInventorySlot& Slot : Bag.Slots)
	{
		TestEqual(TEXT("Swords are marked, stacks are not"), Slot.HasProvenance(), Slot.ItemId == Sword);
		if (Slot.HasProvenance())
		{
			Marks.Add(Slot.Provenance);
		}
	}
	if (!TestEqual(TEXT("Two marks"), Marks.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("Each sword is its own"), Marks[0].InstanceId != Marks[1].InstanceId);
	for (const FDAItemProvenance& Mark : Marks)
	{
		TestTrue(TEXT("Rated with the roll's tier"), Mark.bRated && Mark.Quality == EDACraftQualityTier::Fine);
		TestEqual(TEXT("Maker"), Mark.MakerName, FString(TEXT("Edda")));
		TestEqual(TEXT("Where"), Mark.Origin, FName(TEXT("Region_OldMill")));
	}

	// No room for the second sword: nothing is spent or made.
	FDAInventory Full = MakeBag(3);
	Full.AddItem(Catalog, Ingot, 6);
	Full.AddItem(Catalog, Nails, 50);
	const FDAInventory Before = Full;
	TestEqual(TEXT("No room"), Full.CraftWithProvenance(Catalog, Catalog.GetRecipe(), Stamp), EDAInventoryResult::NotEnoughSpace);
	TestTrue(TEXT("Nothing changed"), Full.Slots == Before.Slots);
	TestEqual(TEXT("CanCraft says the same, so no roll is made"), Full.CanCraft(Catalog, Catalog.GetRecipe()), EDAInventoryResult::NotEnoughSpace);

	// Marks switched off: an unset stamp is a plain craft.
	FDAInventory Plain = MakeBag(4);
	Plain.AddItem(Catalog, Ingot, 3);
	TestEqual(TEXT("Crafts without a mark"), Plain.CraftWithProvenance(Catalog, Catalog.GetRecipe(), FDAItemProvenance()), EDAInventoryResult::Success);
	TestFalse(TEXT("Nothing marked"), Plain.Slots.ContainsByPredicate([](const FDAInventorySlot& Slot) { return Slot.HasProvenance(); }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMakersMarkMovesTest, "DA.Gameplay.Items.MakersMark.FollowsTheItem", MarkTestFlags)
bool FDAMakersMarkMovesTest::RunTest(const FString& Parameters)
{
	const FMarkCatalog Catalog;
	const FDAEquipmentLayout Layout = FDAEquipmentLayout::MakeDefault();
	const int32 MainHand = Layout.Slots.IndexOfByPredicate([](const FDAEquipmentSlotDefinition& Slot) { return Slot.SlotName == FName(TEXT("MainHand")); });
	if (!TestTrue(TEXT("There is a main hand"), MainHand != INDEX_NONE))
	{
		return false;
	}
	const FDAItemProvenance First = MakeMark(EDACraftQualityTier::Masterwork);
	const FDAItemProvenance Second = MakeMark(EDACraftQualityTier::Crude);

	FDAInventory Bag = MakeBag(3);
	Bag.Slots[0] = MarkedSword(First, 12);
	TestEqual(TEXT("Moves to an empty slot"), Bag.MoveItem(Catalog, 0, 2, 1), EDAInventoryResult::Success);
	TestTrue(TEXT("With wear and mark"), Bag.Slots[2] == MarkedSword(First, 12));
	TestTrue(TEXT("Leaving nothing"), Bag.Slots[0] == FDAInventorySlot());
	Bag.Slots[0] = MarkedSword(Second);
	TestEqual(TEXT("Two marked swords swap"), Bag.MoveItem(Catalog, 0, 2, 1), EDAInventoryResult::Success);
	TestTrue(TEXT("Each keeps its own"), Bag.Slots[0] == MarkedSword(First, 12) && Bag.Slots[2] == MarkedSword(Second));

	FDAEquipment Worn;
	Worn.Initialize(Layout);
	TestEqual(TEXT("Goes on"), Worn.EquipFromInventory(Catalog, Layout, Bag, 0, MainHand), EDAEquipmentResult::Success);
	TestTrue(TEXT("Worn with its mark"), Worn.GetProvenance(MainHand) == First);
	TestEqual(TEXT("Swaps with the other"), Worn.EquipFromInventory(Catalog, Layout, Bag, 2, MainHand), EDAEquipmentResult::Success);
	TestTrue(TEXT("The new one's mark"), Worn.GetProvenance(MainHand) == Second);
	TestTrue(TEXT("The old one is back in the bag, mark and wear"), Bag.Slots.Contains(MarkedSword(First, 12)));
	TestEqual(TEXT("Comes off"), Worn.UnequipToInventory(Catalog, Layout, Bag, MainHand), EDAEquipmentResult::Success);
	TestFalse(TEXT("The empty slot keeps nothing"), Worn.GetProvenance(MainHand).IsSet());

	FDAInventory Vault = MakeBag(3);
	TestEqual(TEXT("Into the bank"), UDABankComponent::TransferItem(Catalog, Bag, Vault, Sword, 2), EDAInventoryResult::Success);
	TestTrue(TEXT("Both as they were"), Vault.Slots.Contains(MarkedSword(First, 12)) && Vault.Slots.Contains(MarkedSword(Second)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMakersMarkSpendTest, "DA.Gameplay.Items.MakersMark.BestIsSpentLast", MarkTestFlags)
bool FDAMakersMarkSpendTest::RunTest(const FString& Parameters)
{
	const FDAItemProvenance Best = MakeMark(EDACraftQualityTier::Masterwork);
	FDAInventory Bag = MakeBag(3);
	Bag.Slots[0] = MarkedSword(MakeMark(EDACraftQualityTier::Crude));
	Bag.Slots[1] = FDAInventorySlot(Sword, 1);
	Bag.Slots[2] = MarkedSword(Best);

	Bag.RemoveItem(Sword, 1);
	TestTrue(TEXT("The plain one goes first"), Bag.Slots[1].IsEmpty());
	Bag.RemoveItem(Sword, 1);
	TestTrue(TEXT("Then the crude one"), Bag.Slots[0].IsEmpty());
	TestTrue(TEXT("The masterwork is left"), Bag.Slots[2] == MarkedSword(Best));
	TestEqual(TEXT("It can still be spent"), Bag.RemoveItem(Sword, 1), EDAInventoryResult::Success);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMakersMarkDeathTest, "DA.Gameplay.Items.MakersMark.DeathAndLoot", MarkTestFlags)
bool FDAMakersMarkDeathTest::RunTest(const FString& Parameters)
{
	const FMarkCatalog Catalog;
	const FDAEquipmentLayout Layout = FDAEquipmentLayout::MakeDefault();
	const int32 MainHand = Layout.Slots.IndexOfByPredicate([](const FDAEquipmentSlotDefinition& Slot) { return Slot.SlotName == FName(TEXT("MainHand")); });
	if (!TestTrue(TEXT("There is a main hand"), MainHand != INDEX_NONE))
	{
		return false;
	}
	const FDAItemProvenance Carried = MakeMark(EDACraftQualityTier::Standard);
	const FDAItemProvenance Wielded = MakeMark(EDACraftQualityTier::Fine);
	FDAInventory Bag = MakeBag(2);
	Bag.Slots[0] = MarkedSword(Carried);
	FDAEquipment Worn;
	Worn.Initialize(Layout);
	Worn.Items[MainHand] = Sword;
	Worn.SetWear(MainHand, 30);
	Worn.SetProvenance(MainHand, Wielded);

	const FDADeathDropResult Drop = FDADeathDrop::Compute(Catalog, EDAZoneRiskTier::Full,
		FDADeathDropRules::MakeDefault(EDAZoneRiskTier::Full), Bag, Layout, Worn, 7);
	if (!TestEqual(TEXT("Both swords drop"), Drop.Drops.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("The carried one's mark"), Drop.Drops[0].Provenance == Carried);
	TestTrue(TEXT("The worn one's mark"), Drop.Drops[1].Provenance == Wielded);
	TestFalse(TEXT("Nothing stays behind on the body"), Drop.EquipmentAfter.GetProvenance(MainHand).IsSet());

	// Another player takes it: a line of history, nothing else changes.
	FDAInventory Remains = MakeBag(2);
	Remains.Slots[0] = MarkedSword(Wielded, 30);
	Remains.Slots[1] = FDAInventorySlot(Ingot, 4);
	FDAInventory Looter = MakeBag(2);
	const FDAProvenanceEvent Plunder = MakePlunder(TEXT("Wulf"));
	TestEqual(TEXT("Looted"), FDALootRules::TakeAll(Catalog, Remains, Looter, nullptr, Plunder), EDALootResult::Success);
	FDAItemProvenance Expected = Wielded;
	Expected.History.Add(Plunder);
	TestTrue(TEXT("Same sword, one line longer"), Looter.Slots[0] == MarkedSword(Expected, 30));
	TestTrue(TEXT("Unmarked goods stay unmarked"), Looter.Slots[1] == FDAInventorySlot(Ingot, 4));

	// The victim takes it back: no event is passed, and no line is added.
	Remains.Slots[0] = MarkedSword(Wielded, 30);
	FDAInventory Victim = MakeBag(1);
	FDALootRules::TakeSlot(Catalog, Remains, Victim, 0);
	TestTrue(TEXT("Taken back as it was"), Victim.Slots[0] == MarkedSword(Wielded, 30));

	// A full bag: the item stays in the remains without a line.
	Remains.Slots[0] = MarkedSword(Wielded, 30);
	TestEqual(TEXT("No room"), FDALootRules::TakeSlot(Catalog, Remains, Victim, 0, Plunder), EDALootResult::NotEnoughSpace);
	TestTrue(TEXT("Still as it lay"), Remains.Slots[0] == MarkedSword(Wielded, 30));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMakersMarkSaveTest, "DA.Gameplay.Items.MakersMark.SavedInBags", MarkTestFlags)
bool FDAMakersMarkSaveTest::RunTest(const FString& Parameters)
{
	const FMarkCatalog Catalog;
	FDASaveCodec Codec;
	FString Error;
	FDAItemProvenance Mark = MakeMark(EDACraftQualityTier::Masterwork);
	FDAItemProvenanceRules::RecordEvent(Mark, MakePlunder(TEXT("Wulf")));

	FDAPlayerSaveRecord Record;
	Record.PlayerKey = TEXT("steam_1");
	Record.Slots.Add(FDAInventorySlot(Ingot, 4));
	Record.Slots.Add(FDAInventorySlot());
	Record.Slots.Add(MarkedSword(Mark, 8));
	FDAPlayerSaveRecord Loaded;
	TestEqual(TEXT("Loads"), Codec.DecodePlayer(Codec.EncodePlayer(Record), Loaded, Error), EDASaveLoadResult::Success);
	TestTrue(TEXT("Every slot as it was: maker, quality, history and wear"), Loaded.Slots == Record.Slots);
	TestTrue(TEXT("No section is left over"), Loaded.Sections.IsEmpty());

	// Back into bags: in place, and squeezed into fewer slots than were saved.
	FDAInventory Same = MakeBag(3);
	TestEqual(TEXT("Restores"), FDAPersistenceRules::RestoreInventory(Same, Loaded.Slots, Catalog), EDAInventoryResult::Success);
	TestTrue(TEXT("In place"), Same.Slots == Record.Slots);
	const FDAItemProvenance Other = MakeMark(EDACraftQualityTier::Crude);
	const FDAInventorySlot Beyond[] = { FDAInventorySlot(), FDAInventorySlot(), MarkedSword(Mark, 8), MarkedSword(Other, 8) };
	FDAInventory Fewer = MakeBag(2);
	TestEqual(TEXT("Restores into fewer slots"), FDAPersistenceRules::RestoreInventory(Fewer, Beyond, Catalog), EDAInventoryResult::Success);
	TestTrue(TEXT("Each moved sword keeps its own mark"), Fewer.Slots[0] == MarkedSword(Mark, 8) && Fewer.Slots[1] == MarkedSword(Other, 8));

	// A save from before marks has no such section.
	FDAPlayerSaveRecord Old = Record;
	Old.Slots[2] = FDAInventorySlot(Sword, 1);
	Codec.DecodePlayer(Codec.EncodePlayer(Old), Loaded, Error);
	TestTrue(TEXT("Loads unmarked"), Loaded.Slots == Old.Slots);

	FDASaveSection Bad;
	Bad.Id = TEXT("DAItemMarks");
	Bad.Version = 1;
	Bad.Data = { 1, 0, 0, 0 };
	Old.Sections.Add(Bad);
	TestEqual(TEXT("A damaged section is refused"), Codec.DecodePlayer(Codec.EncodePlayer(Old), Loaded, Error), EDASaveLoadResult::BadData);
	Old.Sections.Last().Version = 2;
	TestEqual(TEXT("A newer one still loads"), Codec.DecodePlayer(Codec.EncodePlayer(Old), Loaded, Error), EDASaveLoadResult::Success);
	TestTrue(TEXT("And is carried along unread"), Loaded.Sections == Old.Sections);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMakersMarkGearSaveTest, "DA.Gameplay.Items.MakersMark.SavedOnWornGear", MarkTestFlags)
bool FDAMakersMarkGearSaveTest::RunTest(const FString& Parameters)
{
	const FMarkCatalog Catalog;
	const FDAEquipmentLayout Layout = FDAEquipmentLayout::MakeDefault();
	FDASavedGear Saved;
	Saved.SlotName = TEXT("MainHand");
	Saved.SlotIndex = Layout.Slots.IndexOfByPredicate([](const FDAEquipmentSlotDefinition& Slot) { return Slot.SlotName == FName(TEXT("MainHand")); });
	Saved.ItemId = Sword;
	Saved.Wear = 5;
	Saved.Provenance = MakeMark(EDACraftQualityTier::Fine);

	TArray<uint8> Data;
	TArray<FDASavedGear> Loaded;
	FString Error;
	DAEquipmentPersistence::Write({ Saved }, Data);
	TestTrue(TEXT("Reads"), DAEquipmentPersistence::Read(DAEquipmentPersistence::SectionVersion, Data, Loaded, Error));
	TestTrue(TEXT("As written"), Loaded == TArray<FDASavedGear>({ Saved }));

	FDAEquipment Worn;
	Worn.Initialize(Layout);
	FDAInventory Bags = MakeBag(1);
	TestTrue(TEXT("Restores"), DAEquipmentPersistence::Restore(Loaded, Catalog, Layout, Worn, Bags, Error));
	TestTrue(TEXT("Worn with its mark"), Worn.GetProvenance(Saved.SlotIndex) == Saved.Provenance);
	TestTrue(TEXT("And captured with it again"), DAEquipmentPersistence::Capture(Worn, Layout, {}) == Loaded);

	// Its slot is gone from the layout: into the bags, mark and all.
	FDAEquipmentLayout Smaller = Layout;
	Smaller.Slots.RemoveAt(Saved.SlotIndex);
	TestTrue(TEXT("Restores without the slot"), DAEquipmentPersistence::Restore(Loaded, Catalog, Smaller, Worn, Bags, Error));
	TestTrue(TEXT("In the bags with its mark"), Bags.Slots[0] == MarkedSword(Saved.Provenance, 5));

	// Version 1, from before marks.
	FDASaveWriter Writer;
	Writer.WriteU32(1);
	Writer.WriteName(Saved.SlotName);
	Writer.WriteU8(static_cast<uint8>(Saved.SlotIndex));
	Writer.WriteName(Sword);
	Writer.WriteI32(5);
	TestTrue(TEXT("Old saves still read"), DAEquipmentPersistence::Read(1, Writer.GetBuffer(), Loaded, Error));
	Saved.Provenance.Reset();
	TestTrue(TEXT("Unmarked"), Loaded == TArray<FDASavedGear>({ Saved }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMakersMarkTextTest, "DA.Gameplay.Items.MakersMark.HistoryAndText", MarkTestFlags)
bool FDAMakersMarkTextTest::RunTest(const FString& Parameters)
{
	const TGuardValue<int32> KeepTwo(GetMutableDefault<UDACraftingSettings>()->MakersMarks.HistoryLines, 2);

	FDAItemProvenance Mark = MakeMark(EDACraftQualityTier::Fine);
	TestEqual(TEXT("A fresh mark"), FDAItemProvenanceText::Describe(Mark).ToString(), FString(TEXT("Fine work by Edda, made in Old Mill")));
	for (const TCHAR* Taker : { TEXT("Wulf"), TEXT("Osric"), TEXT("Hild") })
	{
		FDAItemProvenanceRules::RecordEvent(Mark, MakePlunder(Taker));
	}
	if (TestEqual(TEXT("Only as many lines as the setting keeps"), Mark.History.Num(), 2))
	{
		TestEqual(TEXT("The oldest went"), Mark.History[0].ActorName, FString(TEXT("Osric")));
	}
	TestEqual(TEXT("One line per event"), FDAItemProvenanceText::Describe(Mark).ToString(),
		FString(TEXT("Fine work by Edda, made in Old Mill\nTaken from the remains of Bram by Osric.\nTaken from the remains of Bram by Hild.")));
	TestEqual(TEXT("Places can be named by the caller"),
		FDAItemProvenanceText::MakerLine(Mark, [](FName Place) { return FString(TEXT("the Old Mill")); }).ToString(),
		FString(TEXT("Fine work by Edda, made in the Old Mill")));

	const FDAItemProvenance Unrated = FDAItemProvenanceRules::MakeCraftStamp(TEXT("Edda"), FString(), NAME_None, TOptional<EDACraftQualityTier>(), 1000);
	TestEqual(TEXT("With quality rolls off it claims no quality"), FDAItemProvenanceText::Describe(Unrated).ToString(), FString(TEXT("The work of Edda")));
	TestTrue(TEXT("Nothing to say about an unmarked item"), FDAItemProvenanceText::Describe(FDAItemProvenance()).IsEmpty());

	FDAItemProvenance None;
	FDAItemProvenanceRules::RecordEvent(None, MakePlunder(TEXT("Wulf")));
	TestTrue(TEXT("Unmarked items gather no history"), None.History.IsEmpty() && !None.IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMakersMarkSoulTest, "DA.Gameplay.Items.MakersMark.CarriesTheSoul", MarkTestFlags)
bool FDAMakersMarkSoulTest::RunTest(const FString& Parameters)
{
	const FDAItemProvenance Plain = MakeMark(EDACraftQualityTier::Fine);
	TestNull(TEXT("New marks have no soul yet"), Plain.FindSoul());

	FDAItemProvenance Mark = Plain;
	FDAItemSoul& Soul = Mark.Soul.AddDefaulted_GetRef();
	Soul.Habits.Defence = 200;
	Soul.Ritual.WhisperedName = TEXT("Ashwake");
	Soul.Lineage.AddDefaulted_GetRef().Custody.AddDefaulted_GetRef().Name = TEXT("Bram");
	TestTrue(TEXT("A soul tells two marks apart"), Mark != Plain);

	FDAItemProvenance Renamed = Mark;
	Renamed.Soul[0].Ritual.WhisperedName = TEXT("ashwake");
	TestTrue(TEXT("Names differ by case"), Renamed != Mark);
	FDAItemProvenance OtherHands = Mark;
	OtherHands.Soul[0].Lineage[0].Custody[0].Name = TEXT("Wulf");
	TestTrue(TEXT("So does who gathered it"), OtherHands != Mark);

	FDAInventory From = MakeBag(1);
	FDAInventory To = MakeBag(1);
	From.Slots[0] = MarkedSword(Mark);
	const FMarkCatalog Catalog;
	TestEqual(TEXT("Moves"), FDAInventory::Transfer(Catalog, From, To, Sword, 1), EDAInventoryResult::Success);
	TestTrue(TEXT("The soul moved too"), To.Slots[0].Provenance == Mark && From.Slots[0].IsEmpty());

	FDAMakersMarkRules Rules;
	Rules.bTradersStripMarks = true;
	TestNull(TEXT("Traders drop it"), FDAItemProvenanceRules::SoldOnByTrader(Mark, Rules).FindSoul());
	return true;
}

} // namespace DAMakersMarkTests

#endif // WITH_DEV_AUTOMATION_TESTS
