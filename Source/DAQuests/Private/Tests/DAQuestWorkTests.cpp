// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Job-board supply orders: working NPCs who are out of an input ask for it, at their own price plus a premium.
// Uses the code preset items, recipes and archetypes. Run: Automation RunTests DA.Quests.Work

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcArchetype.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulation.h"
#include "DAQuestGenerator.h"
#include "DAQuestPurse.h"
#include "DAQuestRules.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "Items/DARecipeDefinition.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAQuestWorkTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	const FName Vale(TEXT("Vale"));

	/** Preset items, recipes and archetypes. */
	class FPresetWorld : public FDAItemCatalog, public FDANpcArchetypeSource
	{
	public:
		FPresetWorld()
		{
			Package.Reset(CreatePackage(*FString::Printf(TEXT("/Temp/DAQuestWorkTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits))));
			Package->SetFlags(RF_Transient);
			for (const FName Id : DAItemPresets::GetItemIds())
			{
				Items.Add(Id, TStrongObjectPtr<UDAItemDefinition>(DAItemPresets::CreateItem(Id, Package.Get())));
			}
			for (const FName Id : DAItemPresets::GetRecipeIds())
			{
				Recipes.Add(Id, TStrongObjectPtr<UDARecipeDefinition>(DAItemPresets::CreateRecipe(Id, Package.Get())));
			}
			for (const FName Id : DANpcArchetypePresets::GetIds())
			{
				UDANpcArchetype* Archetype = DANpcArchetypePresets::Create(Id, Package.Get());
				// These tests are about NPCs that have run out of materials: drop the presets' starter materials and
				// keep only food and kit (anything not a recipe input).
				Archetype->StartingItems.RemoveAll([](const FDAItemAmount& Item)
				{
					return Item.Item.PrimaryAssetName != FName(TEXT("Item_SaltedMeat")) && Item.Item.PrimaryAssetName != FName(TEXT("Item_Spear"));
				});
				Archetypes.Add(Id, TStrongObjectPtr<UDANpcArchetype>(Archetype));
			}
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName Id) const override { const auto* F = Items.Find(Id); return F ? F->Get() : nullptr; }
		virtual const UDARecipeDefinition* FindRecipeDefinition(FName Id) const override { const auto* F = Recipes.Find(Id); return F ? F->Get() : nullptr; }
		virtual const UDANpcArchetype* FindArchetype(FName Id) const override { const auto* F = Archetypes.Find(Id); return F ? F->Get() : nullptr; }

		FDANpcId Spawn(FDANpcSimulation& Sim, FName Role, TArray<FDAItemAmount> Extra = {})
		{
			FDANpcSpawnParams Params;
			Params.ArchetypeId = DANpcArchetypePresets::MakeId(TEXT("Faction_EmberCrown"), Role);
			Params.HomeRegion = Vale;
			Params.ExtraItems = MoveTemp(Extra);
			const FDANpcSimContext Context(*this, *this, 4.0);
			return Sim.AddNpc(Context, Params);
		}

		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
		TMap<FName, TStrongObjectPtr<UDARecipeDefinition>> Recipes;
		TMap<FName, TStrongObjectPtr<UDANpcArchetype>> Archetypes;
	};

	class FRichPurse : public IDAQuestNpcPurse
	{
	public:
		virtual int64 GetCoins(FDANpcId) const override { return 100000; }
		virtual bool TryTake(FDANpcId, int64) override { return true; }
		virtual bool Give(FDANpcId, int64) override { return true; }
	};

	TArray<FDAQuest> Generate(const FPresetWorld& World, const FDANpcSimulation& Sim, const FDAQuestRules& Rules)
	{
		FDAQuestGenInput Input(Sim, World, Rules);
		Input.Region = Vale;
		Input.Room = 10;
		Input.Catalog = &World;
		static FRichPurse Purse;
		Input.Purse = &Purse;
		TArray<FDAQuest> Out;
		FDAQuestGenerator::Generate(Input, Out);
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestWorkOrderTest, "DA.Quests.Work.IdleSmithAsksForOre", DAQuestWorkTests::Flags)
bool FDAQuestWorkOrderTest::RunTest(const FString& Parameters)
{
	using namespace DAQuestWorkTests;
	FPresetWorld World;
	FDANpcSimulation Sim;
	const FDANpcId Smith = World.Spawn(Sim, TEXT("Smith"));
	if (!TestTrue(TEXT("Smith spawned"), Smith.IsValid()))
	{
		return false;
	}

	const FDAQuestRules Rules;
	const TArray<FDAQuest> Offers = Generate(World, Sim, Rules);
	if (!TestEqual(TEXT("One order"), Offers.Num(), 1))
	{
		return false;
	}
	const FDAQuest& Order = Offers[0];
	TestTrue(TEXT("A supply order"), Order.Kind == EDAQuestKind::Deliver && Order.Reason == EDAQuestReason::Work);
	TestTrue(TEXT("For iron ore (smelting is the smith's first recipe)"), Order.ItemId == FName(TEXT("Item_IronOre")));
	TestEqual(TEXT("Two batches of two ore"), Order.ItemCount, 4);
	// The smith trades ore at 6 a unit; 4 x 6 = 24, plus 25% for bringing it.
	TestEqual(TEXT("Paid at the smith's own price plus the premium"), Order.RewardCoins, static_cast<int64>(30));
	TestTrue(TEXT("Giver is the smith"), Order.Giver == Smith);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestWorkBusyTest, "DA.Quests.Work.SuppliedOrIdleNpcsDoNotAsk", DAQuestWorkTests::Flags)
bool FDAQuestWorkBusyTest::RunTest(const FString& Parameters)
{
	using namespace DAQuestWorkTests;
	FPresetWorld World;
	FDANpcSimulation Sim;
	World.Spawn(Sim, TEXT("Smith"), {FDAItemAmount(TEXT("Item_IronOre"), 4)});
	World.Spawn(Sim, TEXT("Labourer"));
	World.Spawn(Sim, TEXT("Soldier"));

	FDAQuestRules Rules;
	TestEqual(TEXT("A smith with ore works; labourers and soldiers have no recipes"), Generate(World, Sim, Rules).Num(), 0);

	FDANpcSimulation Sim2;
	World.Spawn(Sim2, TEXT("Tanner"));
	Rules.bWorkOrders = false;
	TestEqual(TEXT("Switched off"), Generate(World, Sim2, Rules).Num(), 0);
	Rules.bWorkOrders = true;
	const TArray<FDAQuest> Offers = Generate(World, Sim2, Rules);
	TestTrue(TEXT("The tanner wants hides"), Offers.Num() == 1 && Offers[0].ItemId == FName(TEXT("Item_Hide")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestWorkRewardTest, "DA.Quests.Work.RewardIsCapped", DAQuestWorkTests::Flags)
bool FDAQuestWorkRewardTest::RunTest(const FString& Parameters)
{
	FDAQuestRules Rules;
	Rules.WorkPremiumPercent = 50;
	Rules.MaxRewardCoins = 100;
	TestEqual(TEXT("10 x 4 + 50%"), FDAQuestLogic::WorkReward(Rules, 10, 4), static_cast<int64>(60));
	TestEqual(TEXT("Capped"), FDAQuestLogic::WorkReward(Rules, 100, 4), static_cast<int64>(100));
	TestEqual(TEXT("Nothing for nothing"), FDAQuestLogic::WorkReward(Rules, 0, 4), static_cast<int64>(0));
	return true;
}

#endif
