// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Gathering nodes: presets, tools, charges, cooldown and regrowth on the world clock.
// Run: Automation RunTests DA.Livelihoods.Gathering

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Gathering/DAGathering.h"
#include "Items/DAItemTags.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillPresets.h"
#include "Tests/DALivelihoodTestCatalog.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGatherPresetsTest, "DA.Livelihoods.Gathering.PresetsValidAndYieldKnownItems", DALivelihoodTests::Flags)
bool FDAGatherPresetsTest::RunTest(const FString& Parameters)
{
	DALivelihoodTests::FPresetCatalog Catalog;
	for (const EDAGatherNodeKind Kind : {EDAGatherNodeKind::Tree, EDAGatherNodeKind::Rock, EDAGatherNodeKind::IronVein, EDAGatherNodeKind::HerbPatch, EDAGatherNodeKind::SaltDeposit,
		EDAGatherNodeKind::BlackOak, EDAGatherNodeKind::BarrowYew, EDAGatherNodeKind::DeepVein, EDAGatherNodeKind::PaleVein,
		EDAGatherNodeKind::MoonwortPatch, EDAGatherNodeKind::MandrakePatch})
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGatherLadderTest, "DA.Livelihoods.Gathering.GatherersNeverRunOutOfWork", DALivelihoodTests::Flags)
bool FDAGatherLadderTest::RunTest(const FString& Parameters)
{
	FDASkillCatalog Skills;
	for (const FDASkillSpec& Spec : DASkillPresets::MakeAll())
	{
		Skills.Add(Spec);
	}
	const FDASkillRules Rules;

	struct FWork
	{
		FName SkillId;
		float Challenge = 0.f;
		int32 Gate = 0;
	};
	TArray<FWork> Work;
	const struct { EDAGatherNodeKind Kind; const TCHAR* Activity; } Nodes[] = {
		{EDAGatherNodeKind::Tree, TEXT("Tree")}, {EDAGatherNodeKind::BlackOak, TEXT("BlackOak")}, {EDAGatherNodeKind::BarrowYew, TEXT("BarrowYew")},
		{EDAGatherNodeKind::Rock, TEXT("Rock")}, {EDAGatherNodeKind::SaltDeposit, TEXT("SaltDeposit")}, {EDAGatherNodeKind::IronVein, TEXT("IronVein")},
		{EDAGatherNodeKind::DeepVein, TEXT("DeepVein")}, {EDAGatherNodeKind::PaleVein, TEXT("PaleVein")},
		{EDAGatherNodeKind::HerbPatch, TEXT("HerbPatch")}, {EDAGatherNodeKind::MoonwortPatch, TEXT("MoonwortPatch")}, {EDAGatherNodeKind::MandrakePatch, TEXT("MandrakePatch")},
	};
	for (const auto& Node : Nodes)
	{
		const FDAGatherNodeRules Preset = FDAGatherLogic::MakePreset(Node.Kind);
		const FName Activity = DASkillActivities::ForGather(Node.Activity);
		const TArray<FDASkillCatalog::FMatch> Matches = Skills.FindMatches(MakeArrayView(&Activity, 1));
		if (!TestEqual(*FString::Printf(TEXT("%s trains one skill"), Node.Activity), Matches.Num(), 1))
		{
			continue;
		}
		FWork& Entry = Work.AddDefaulted_GetRef();
		Entry.SkillId = Matches[0].Spec->SkillId;
		Entry.Challenge = Matches[0].Activity->Challenge;
		Entry.Gate = Preset.RequiredSkillLevel;
		TestTrue(*FString::Printf(TEXT("%s is gated on the skill it trains, or not at all"), Node.Activity),
			Preset.RequiredSkill.IsNone() ? Preset.RequiredSkillLevel == 0 : Preset.RequiredSkill == Entry.SkillId);
	}

	// At every level up to well past mastery there is a node the gatherer may work that still teaches a fair share.
	for (const TCHAR* Skill : {TEXT("Skill_Woodcutting"), TEXT("Skill_Mining"), TEXT("Skill_Herbalism")})
	{
		const FName SkillId(Skill);
		for (int32 Level = 1; Level <= 150; ++Level)
		{
			float Best = 0.f;
			for (const FWork& Entry : Work)
			{
				if (Entry.SkillId == SkillId && Level >= Entry.Gate)
				{
					Best = FMath::Max(Best, FDASkillLogic::ChallengeMultiplier(Rules, Level, Entry.Challenge, 100));
				}
			}
			if (Best < 0.25f)
			{
				AddError(FString::Printf(TEXT("%s has nothing worth gathering at level %d (best %.2f)"), Skill, Level, Best));
				break;
			}
		}
	}

	// The skill check sits between the tool and the cooldown, so the player hears the reason that matters.
	const FDAGatherNodeRules Yew = FDAGatherLogic::MakePreset(EDAGatherNodeKind::BarrowYew);
	const FDAGatherNodeState Full = FDAGatherLogic::MakeFull(Yew);
	TestTrue(TEXT("No axe comes first"), FDAGatherLogic::Check(Full, Yew, false, 1000.0, false) == EDAGatherCheck::MissingTool);
	TestTrue(TEXT("An unpractised hand is refused"), FDAGatherLogic::Check(Full, Yew, true, 1000.0, false) == EDAGatherCheck::NotSkilled);
	TestTrue(TEXT("A practised one is not"), FDAGatherLogic::Check(Full, Yew, true, 1000.0, true) == EDAGatherCheck::Ok);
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
	FDAGatherNodeRules Mined = Rules;
	Mined.RequiredTool = DAItemTags::Item_Tool_Mining;
	TestTrue(TEXT("A better tool is ready sooner"), FDAGatherLogic::Check(State, Mined, true, 1.2, true, 2.f) == EDAGatherCheck::Ok);
	TestTrue(TEXT("A worse one later"), FDAGatherLogic::Check(State, Mined, true, 2.5, true, 0.5f) == EDAGatherCheck::TooSoon);
	TestTrue(TEXT("What is in hand doesn't matter where hands will do"), FDAGatherLogic::Check(State, Rules, true, 1.2, true, 2.f) == EDAGatherCheck::TooSoon);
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
