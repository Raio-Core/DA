// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Wear belongs to the item: it must follow the item everywhere and nothing but a repair may take it away.
// No world is needed. Run: filter "DA.Gameplay.Items.Wear" or "DA.Gameplay.Items.Repair".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Bank/DABankVault.h"
#include "Crafting/DACraftingTags.h"
#include "Items/DAEquipment.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "Items/DARecipeDefinition.h"
#include "Items/DARepair.h"
#include "Loot/DALootRules.h"
#include "Merchant/DAMerchantLogic.h"
#include "Misc/Guid.h"
#include "Persistence/DAPersistenceRules.h"
#include "Persistence/DASaveCodec.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillPresets.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

// The tests sit inside the namespace, not behind a using-directive, so a unity build cannot mix up helper names.
namespace DAItemWearTests
{
	constexpr EAutomationTestFlags ItemWearTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName WoodShield(TEXT("Item_WoodShield"));
	const FName IronShield(TEXT("Item_IronShield"));
	const FName Plank(TEXT("Item_Plank"));
	const FName Ingot(TEXT("Item_IronIngot"));

	/** Every code preset item and recipe, as the game's catalog serves them. */
	class FPresetCatalog : public FDAItemCatalog
	{
	public:
		FPresetCatalog()
		{
			Package.Reset(CreatePackage(*FString::Printf(TEXT("/Temp/DAItemWearTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
			Package->SetFlags(RF_Transient);
			for (const FName Id : DAItemPresets::GetItemIds())
			{
				Items.Add(Id, TStrongObjectPtr<UDAItemDefinition>(DAItemPresets::CreateItem(Id, Package.Get())));
			}
			for (const FName Id : DAItemPresets::GetRecipeIds())
			{
				Recipes.Add(Id, TStrongObjectPtr<UDARecipeDefinition>(DAItemPresets::CreateRecipe(Id, Package.Get())));
			}
		}

		UDAItemDefinition* Edit(FName ItemId) { return Items.FindChecked(ItemId).Get(); }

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

		virtual const UDARecipeDefinition* FindRecipeProducing(FName ItemId) const override
		{
			for (const TPair<FName, TStrongObjectPtr<UDARecipeDefinition>>& Pair : Recipes)
			{
				if (Pair.Value->Outputs.ContainsByPredicate([ItemId](const FDAItemAmount& Output) { return Output.GetItemId() == ItemId; }))
				{
					return Pair.Value.Get();
				}
			}
			return nullptr;
		}

	private:
		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
		TMap<FName, TStrongObjectPtr<UDARecipeDefinition>> Recipes;
	};

	FDAInventory MakeBag(int32 NumSlots)
	{
		FDAInventory Bag;
		Bag.Initialize(NumSlots, 0.f);
		return Bag;
	}

	int32 CountIn(const TArray<FDAItemAmount>& Amounts, FName ItemId)
	{
		const FDAItemAmount* Found = Amounts.FindByPredicate([ItemId](const FDAItemAmount& Amount) { return Amount.GetItemId() == ItemId; });
		return Found ? Found->Count : 0;
	}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAItemWearEquipTest, "DA.Gameplay.Items.Wear.SurvivesUnequip", ItemWearTestFlags)
bool FDAItemWearEquipTest::RunTest(const FString& Parameters)
{
	const FPresetCatalog Catalog;
	const FDAEquipmentLayout Layout = FDAEquipmentLayout::MakeDefault();
	const int32 OffHand = Layout.Slots.IndexOfByPredicate([](const FDAEquipmentSlotDefinition& Slot) { return Slot.SlotName == FName(TEXT("OffHand")); });
	if (!TestTrue(TEXT("There is an off hand"), OffHand != INDEX_NONE))
	{
		return false;
	}

	FDAInventory Bag = MakeBag(4);
	Bag.AddItem(Catalog, WoodShield, 1);
	FDAEquipment Worn;
	Worn.Initialize(Layout);
	TestEqual(TEXT("Shield goes on"), Worn.EquipFromInventory(Catalog, Layout, Bag, 0, OffHand), EDAEquipmentResult::Success);
	Worn.SetWear(OffHand, 40);

	TestEqual(TEXT("Shield comes off"), Worn.UnequipToInventory(Catalog, Layout, Bag, OffHand), EDAEquipmentResult::Success);
	TestTrue(TEXT("The bag holds it as worn as it was"), Bag.Slots[0] == FDAInventorySlot(WoodShield, 1, 40));
	TestEqual(TEXT("The empty slot keeps nothing"), Worn.GetWear(OffHand), 0);

	Worn.EquipFromInventory(Catalog, Layout, Bag, 0, OffHand);
	TestEqual(TEXT("Putting it back on does not mend it"), Worn.GetWear(OffHand), 40);

	// Swapping two shields: each keeps its own.
	Bag.AddItem(Catalog, WoodShield, 1, 7);
	Worn.EquipFromInventory(Catalog, Layout, Bag, 0, OffHand);
	TestEqual(TEXT("The new shield brings its wear"), Worn.GetWear(OffHand), 7);
	TestTrue(TEXT("The old one keeps its own"), Bag.Slots[0] == FDAInventorySlot(WoodShield, 1, 40));

	FName Removed;
	int32 Wear = 0;
	Worn.RemoveFromSlot(OffHand, Removed, &Wear);
	TestEqual(TEXT("A drop says how worn it is"), Wear, 7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAItemWearStacksTest, "DA.Gameplay.Items.Wear.OnlyEqualWearStacks", ItemWearTestFlags)
bool FDAItemWearStacksTest::RunTest(const FString& Parameters)
{
	const FPresetCatalog Catalog;
	FDAInventory Bag = MakeBag(3);
	Bag.AddItem(Catalog, Plank, 2);
	Bag.AddItem(Catalog, Plank, 1, 5);
	Bag.AddItem(Catalog, Plank, 1, 5);
	TestTrue(TEXT("As new"), Bag.Slots[0] == FDAInventorySlot(Plank, 2));
	TestTrue(TEXT("Equally worn ones share a slot"), Bag.Slots[1] == FDAInventorySlot(Plank, 2, 5));
	TestEqual(TEXT("All of them count"), Bag.CountItem(Plank), 4);
	TestEqual(TEXT("Traders count the new ones"), Bag.CountUnwornItem(Plank), 2);

	TestEqual(TEXT("Part of a stack can't join a differently worn one"), Bag.MoveItem(Catalog, 0, 1, 1), EDAInventoryResult::SlotOccupied);
	TestEqual(TEXT("Splitting keeps wear"), Bag.MoveItem(Catalog, 1, 2, 1), EDAInventoryResult::Success);
	TestTrue(TEXT("The split-off part"), Bag.Slots[2] == FDAInventorySlot(Plank, 1, 5));
	TestEqual(TEXT("Whole stacks swap"), Bag.MoveItem(Catalog, 0, 1, 2), EDAInventoryResult::Success);
	TestTrue(TEXT("Swapped, not merged"), Bag.Slots[0] == FDAInventorySlot(Plank, 1, 5));

	TestEqual(TEXT("Not enough new ones"), Bag.RemoveUnwornItem(Plank, 3), EDAInventoryResult::NotEnoughItems);
	TestEqual(TEXT("The new ones go"), Bag.RemoveUnwornItem(Plank, 2), EDAInventoryResult::Success);
	TestEqual(TEXT("The worn ones stay"), Bag.CountItem(Plank), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAItemWearHandoverTest, "DA.Gameplay.Items.Wear.BankLootAndTraders", ItemWearTestFlags)
bool FDAItemWearHandoverTest::RunTest(const FString& Parameters)
{
	const FPresetCatalog Catalog;

	// Bank: in and out.
	FDAInventory Bag = MakeBag(4);
	Bag.AddItem(Catalog, IronShield, 1, 30);
	Bag.AddItem(Catalog, IronShield, 1, 90);
	const FDAInventory Before = Bag;
	FDAInventory TooSmall = MakeBag(1);
	TestEqual(TEXT("No room for both"), UDABankComponent::TransferItem(Catalog, Bag, TooSmall, IronShield, 2), EDAInventoryResult::NotEnoughSpace);
	TestTrue(TEXT("A refused deposit changes nothing"), Bag.Slots == Before.Slots && TooSmall.Slots[0].IsEmpty());
	FDAInventory Vault = MakeBag(4);
	UDABankComponent::TransferItem(Catalog, Bag, Vault, IronShield, 2);
	TestEqual(TEXT("Nothing left behind"), Bag.CountItem(IronShield), 0);
	TestTrue(TEXT("The vault holds both as worn as they were"),
		Vault.Slots.Contains(FDAInventorySlot(IronShield, 1, 30)) && Vault.Slots.Contains(FDAInventorySlot(IronShield, 1, 90)));

	// Remains.
	FDAInventory Remains = MakeBag(1);
	Remains.Slots[0] = FDAInventorySlot(IronShield, 1, 55);
	FDAInventory Looter = MakeBag(2);
	TestEqual(TEXT("Looted"), FDALootRules::TakeSlot(Catalog, Remains, Looter, 0), EDALootResult::Success);
	TestTrue(TEXT("Looted as it lay"), Looter.Slots[0] == FDAInventorySlot(IronShield, 1, 55));

	// A merchant's shelf is only a count, so selling a worn shield and buying it back would mend it.
	FDAMerchantPurseRules Rules;
	FDAMerchantState Merchant;
	Merchant.Lines.Add(FDAMerchantLine(IronShield, 10, 12, 0, 5));
	Merchant.Coins = 100;
	int64 Coins = 0;
	int64 Total = 0;
	TestEqual(TEXT("Worn shield refused"), FDAMerchantLogic::PlayerSells(Catalog, Rules, Merchant, 0, 1, 10, Looter, Coins, 1000, Total), EDAMerchantResult::MissingItems);
	TestEqual(TEXT("And kept"), Looter.CountItem(IronShield), 1);
	Looter.AddItem(Catalog, IronShield, 1);
	TestEqual(TEXT("A new one sells"), FDAMerchantLogic::PlayerSells(Catalog, Rules, Merchant, 0, 1, 10, Looter, Coins, 1000, Total), EDAMerchantResult::Ok);
	TestTrue(TEXT("The worn one is still here"), Looter.Slots[0] == FDAInventorySlot(IronShield, 1, 55));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAItemWearSaveTest, "DA.Gameplay.Items.Wear.SavedWithTheItem", ItemWearTestFlags)
bool FDAItemWearSaveTest::RunTest(const FString& Parameters)
{
	FDASaveCodec Codec;
	const FName WearSection(TEXT("DAItemWear"));
	FString Error;

	FDAPlayerSaveRecord Record;
	Record.PlayerKey = TEXT("steam_1");
	Record.Slots.Add(FDAInventorySlot(Plank, 4));
	Record.Slots.Add(FDAInventorySlot());
	Record.Slots.Add(FDAInventorySlot(IronShield, 1, 62));
	FDASaveSection Other;
	Other.Id = TEXT("Other");
	Other.Version = 2;
	Other.Data = { 9, 8 };
	Record.Sections.Add(Other);

	FDAPlayerSaveRecord Loaded;
	TestEqual(TEXT("Loads"), Codec.DecodePlayer(Codec.EncodePlayer(Record), Loaded, Error), EDASaveLoadResult::Success);
	TestTrue(TEXT("Every slot is as it was, wear included"), Loaded.Slots == Record.Slots);
	TestTrue(TEXT("Only the sections that went in come out"), Loaded.Sections == Record.Sections);

	const FPresetCatalog Catalog;
	FDAInventory Bag = MakeBag(1); // Fewer slots than were saved, so the shield is re-stacked into free space.
	const FDAInventorySlot Lone[] = { FDAInventorySlot(), FDAInventorySlot(IronShield, 1, 62) };
	TestEqual(TEXT("Restores"), FDAPersistenceRules::RestoreInventory(Bag, Lone, Catalog), EDAInventoryResult::Success);
	TestTrue(TEXT("A moved item keeps its wear"), Bag.Slots[0] == FDAInventorySlot(IronShield, 1, 62));

	// A record from before wear existed is one without the section.
	FDAPlayerSaveRecord Old = Record;
	Old.Slots[2].Wear = 0;
	Codec.DecodePlayer(Codec.EncodePlayer(Old), Loaded, Error);
	TestTrue(TEXT("Loads as unworn"), Loaded.Slots == Old.Slots && Loaded.Sections == Old.Sections);

	FDASaveSection Bad;
	Bad.Id = WearSection;
	Bad.Version = 1;
	Bad.Data = { 1, 0, 0, 0 };
	Old.Sections.Add(Bad);
	TestEqual(TEXT("A damaged wear section is refused"), Codec.DecodePlayer(Codec.EncodePlayer(Old), Loaded, Error), EDASaveLoadResult::BadData);
	Old.Sections.Last().Version = 2;
	TestEqual(TEXT("A newer one still loads"), Codec.DecodePlayer(Codec.EncodePlayer(Old), Loaded, Error), EDASaveLoadResult::Success);
	TestTrue(TEXT("And is carried along unread"), Loaded.Sections == Old.Sections);

	Record.Slots[2].Wear = -5;
	TestFalse(TEXT("Negative wear is malformed"), FDAPersistenceRules::ValidatePlayerRecord(Record, Record.PlayerKey, &Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARepairQuoteTest, "DA.Gameplay.Items.Repair.Quote", ItemWearTestFlags)
bool FDARepairQuoteTest::RunTest(const FString& Parameters)
{
	FPresetCatalog Catalog;
	FDARepairTuning Tuning; // The shipped defaults, whatever this project's ini says.
	FDARepairQuote Quote;

	TestTrue(TEXT("Repairs are forge work by default"), Tuning.Station == DACraftingTags::Station_Forge);

	// Iron shield: 180 durability, made from 4 ingots and 2 planks.
	TestEqual(TEXT("Broken shield"), FDARepairRules::Quote(Catalog, IronShield, 180, 1, Tuning, Quote), EDARepairResult::Success);
	TestEqual(TEXT("All points back"), Quote.Points, 180);
	TestEqual(TEXT("Untrained: half the recipe x1.5, ingots"), CountIn(Quote.Materials, Ingot), 3);
	TestEqual(TEXT("Untrained: planks"), CountIn(Quote.Materials, Plank), 2);
	TestTrue(TEXT("Untrained: 12.8 s x1.25"), FMath::IsNearlyEqual(Quote.Seconds, 16.f, 0.01f));

	FDARepairQuote Master;
	FDARepairRules::Quote(Catalog, IronShield, 180, 100, Tuning, Master);
	TestEqual(TEXT("Master: ingots"), CountIn(Master.Materials, Ingot), 2);
	TestEqual(TEXT("Master: planks"), CountIn(Master.Materials, Plank), 1);
	TestTrue(TEXT("Master is quicker"), Master.Seconds < Quote.Seconds);
	TestEqual(TEXT("The work itself is the same"), Master.BaseSeconds, Quote.BaseSeconds);

	FDARepairQuote Beyond;
	FDARepairRules::Quote(Catalog, IronShield, 180, 100000, Tuning, Beyond);
	TestEqual(TEXT("No level goes below the mastery time"), Beyond.Seconds, Master.Seconds);

	FDARepairRules::Quote(Catalog, IronShield, 1, 1, Tuning, Quote);
	TestEqual(TEXT("A scratch still takes one ingot"), CountIn(Quote.Materials, Ingot), 1);
	TestEqual(TEXT("But no plank"), CountIn(Quote.Materials, Plank), 0);
	Tuning.bAlwaysCostsSomething = false;
	FDARepairRules::Quote(Catalog, IronShield, 1, 1, Tuning, Quote);
	TestTrue(TEXT("Unless that is switched off"), Quote.Materials.IsEmpty());

	Catalog.Edit(IronShield)->RepairMaterials = { FDAItemAmount(Plank, 10) };
	FDARepairRules::Quote(Catalog, IronShield, 90, 1, Tuning, Quote);
	TestEqual(TEXT("The item's own cost wins: 10 x half worn x1.5, rounded"), CountIn(Quote.Materials, Plank), 8);
	TestEqual(TEXT("And replaces the recipe"), CountIn(Quote.Materials, Ingot), 0);

	TestEqual(TEXT("As new"), FDARepairRules::Quote(Catalog, WoodShield, 0, 1, Tuning, Quote), EDARepairResult::NothingToRepair);
	TestEqual(TEXT("Nothing there"), FDARepairRules::Quote(Catalog, NAME_None, 10, 1, Tuning, Quote), EDARepairResult::NothingToRepair);
	Catalog.Edit(WoodShield)->MaxDurability = 0;
	TestEqual(TEXT("Indestructible"), FDARepairRules::Quote(Catalog, WoodShield, 10, 1, Tuning, Quote), EDARepairResult::NothingToRepair);
	TestEqual(TEXT("No recipe and no cost of its own"), FDARepairRules::Quote(Catalog, TEXT("Item_IronOre"), 10, 1, Tuning, Quote), EDARepairResult::NotRepairable);
	Tuning.bEnabled = false;
	TestEqual(TEXT("Switched off"), FDARepairRules::Quote(Catalog, IronShield, 10, 1, Tuning, Quote), EDARepairResult::Disabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARepairPresetsTest, "DA.Gameplay.Items.Repair.PresetGearAndSkill", ItemWearTestFlags)
bool FDARepairPresetsTest::RunTest(const FString& Parameters)
{
	const FPresetCatalog Catalog;
	const FDARepairTuning Tuning;
	for (const FName RecipeId : DAItemPresets::GetRecipeIds())
	{
		for (const FDAItemAmount& Output : Catalog.FindRecipeDefinition(RecipeId)->Outputs)
		{
			const UDAItemDefinition* Def = Catalog.FindItemDefinition(Output.GetItemId());
			if (Def && Def->IsEquippable() && Def->MaxDurability > 0)
			{
				FDARepairQuote Quote;
				TestEqual(FString::Printf(TEXT("%s can be repaired"), *Output.GetItemId().ToString()),
					FDARepairRules::Quote(Catalog, Output.GetItemId(), Def->MaxDurability, 1, Tuning, Quote), EDARepairResult::Success);
				TestFalse(FString::Printf(TEXT("%s costs something"), *Output.GetItemId().ToString()), Quote.Materials.IsEmpty());
			}
		}
	}

	const FDASkillSpec* Trained = nullptr;
	int32 NumTrained = 0;
	const TArray<FDASkillSpec> Skills = DASkillPresets::MakeAll();
	for (const FDASkillSpec& Spec : Skills)
	{
		if (Spec.Activities.ContainsByPredicate([](const FDASkillActivity& Activity) { return Activity.ActivityKey == DASkillActivities::ForRepair(); }))
		{
			Trained = &Spec;
			++NumTrained;
		}
	}
	TestEqual(TEXT("One skill learns from repairs"), NumTrained, 1);
	TestTrue(TEXT("The one that makes them cheaper"), Trained && Trained->SkillId == Tuning.RepairSkill);
	return true;
}

} // namespace DAItemWearTests

#endif // WITH_DEV_AUTOMATION_TESTS
