// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Gathering nodes: presets, tools, charges, cooldown and regrowth on the world clock.
// Run: Automation RunTests DA.Livelihoods.Gathering

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Gathering/DAGathering.h"
#include "Items/DAItemTags.h"
#include "Tests/DALivelihoodTestCatalog.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGatherPresetsTest, "DA.Livelihoods.Gathering.PresetsValidAndYieldKnownItems", DALivelihoodTests::Flags)
bool FDAGatherPresetsTest::RunTest(const FString& Parameters)
{
	DALivelihoodTests::FPresetCatalog Catalog;
	for (const EDAGatherNodeKind Kind : {EDAGatherNodeKind::Tree, EDAGatherNodeKind::Rock, EDAGatherNodeKind::IronVein, EDAGatherNodeKind::HerbPatch, EDAGatherNodeKind::SaltDeposit})
	{
		const FDAGatherNodeRules Rules = FDAGatherLogic::MakePreset(Kind);
		const FString Name = UEnum::GetValueAsString(Kind);
		TestEqual(*FString::Printf(TEXT("%s validates"), *Name), Rules.Validate(), FString());
		for (const FDALootEntry& Entry : Rules.Yield.Entries)
		{
			TestNotNull(*FString::Printf(TEXT("%s yields a known item (%s)"), *Name, *Entry.Item.GetItemId().ToString()), Catalog.FindItemDefinition(Entry.Item.GetItemId()));
		}
		TestFalse(*FString::Printf(TEXT("%s has a prompt"), *Name), Rules.Verb.IsEmpty() || Rules.NodeName.IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGatherToolsTest, "DA.Livelihoods.Gathering.RightToolForTheJob", DALivelihoodTests::Flags)
bool FDAGatherToolsTest::RunTest(const FString& Parameters)
{
	DALivelihoodTests::FPresetCatalog Catalog;
	const FGameplayTag Wood = DAItemTags::Item_Tool_Woodcutting;
	const FGameplayTag Mining = DAItemTags::Item_Tool_Mining;
	TestTrue(TEXT("Axe fells trees"), FDAGatherLogic::HasTool(Catalog, TEXT("Item_Axe"), Wood));
	TestFalse(TEXT("Sword does not"), FDAGatherLogic::HasTool(Catalog, TEXT("Item_Sword"), Wood));
	TestFalse(TEXT("Bare hands do not"), FDAGatherLogic::HasTool(Catalog, NAME_None, Wood));
	TestTrue(TEXT("Pickaxe mines"), FDAGatherLogic::HasTool(Catalog, TEXT("Item_Pickaxe"), Mining));
	TestFalse(TEXT("Axe does not mine"), FDAGatherLogic::HasTool(Catalog, TEXT("Item_Axe"), Mining));
	TestTrue(TEXT("Herbs need no tool"), FDAGatherLogic::HasTool(Catalog, NAME_None, FGameplayTag()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGatherChargesTest, "DA.Livelihoods.Gathering.ChargesCooldownAndRegrowth", DALivelihoodTests::Flags)
bool FDAGatherChargesTest::RunTest(const FString& Parameters)
{
	FDAGatherNodeRules Rules = FDAGatherLogic::MakePreset(EDAGatherNodeKind::HerbPatch);
	Rules.Charges = 2;
	Rules.RegrowWorldHours = 12.f;
	Rules.UseCooldownSeconds = 2.f;
	FDAGatherNodeState State = FDAGatherLogic::MakeFull(Rules);

	TestTrue(TEXT("First use ok"), FDAGatherLogic::Check(State, Rules, true, 1000.0) == EDAGatherCheck::Ok);
	FDAGatherLogic::Consume(State, Rules, 5.0);
	TestTrue(TEXT("Too soon for the same player"), FDAGatherLogic::Check(State, Rules, true, 1.0) == EDAGatherCheck::TooSoon);
	TestTrue(TEXT("Missing tool is reported before the cooldown"), FDAGatherLogic::Check(State, Rules, false, 1000.0) == EDAGatherCheck::MissingTool);
	FDAGatherLogic::Consume(State, Rules, 6.0);
	TestEqual(TEXT("Spent"), State.ChargesLeft, 0);
	TestTrue(TEXT("Spent node refuses"), FDAGatherLogic::Check(State, Rules, true, 1000.0) == EDAGatherCheck::Depleted);

	FDAGatherLogic::Refresh(State, Rules, 17.0);
	TestEqual(TEXT("Not grown back at 11h"), State.ChargesLeft, 0);
	FDAGatherLogic::Refresh(State, Rules, 18.0);
	TestEqual(TEXT("Grown back 12 world hours after it was spent"), State.ChargesLeft, 2);
	return true;
}

#endif
