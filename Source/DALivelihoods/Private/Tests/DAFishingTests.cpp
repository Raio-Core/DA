// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Fishing: what bites where and when, how long it takes, and a spot's stock.
// Run: Automation RunTests DA.Livelihoods.Fishing

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Fishing/DAFishing.h"
#include "Gathering/DAGathering.h"
#include "Items/DAItemTags.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillPresets.h"
#include "Tests/DALivelihoodTestCatalog.h"

namespace DAFishingTests
{
	float Share(EDAFishingWater Water, const FDAFishingConditions& Conditions, float Level, const TCHAR* Species)
	{
		int32 Hits = 0;
		constexpr int32 Rolls = 2000;
		for (int32 i = 0; i < Rolls; ++i)
		{
			const FDAFishSpecies* Fish = FDAFishingLogic::PickSpecies(Water, Conditions, Level, (i + 0.5f) / Rolls);
			Hits += Fish && Fish->SpeciesId == FName(Species) ? 1 : 0;
		}
		return static_cast<float>(Hits) / Rolls;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFishingSpeciesTest, "DA.Livelihoods.Fishing.EveryFishIsRealAndCatchable", DALivelihoodTests::Flags)
bool FDAFishingSpeciesTest::RunTest(const FString& Parameters)
{
	DALivelihoodTests::FPresetCatalog Catalog;
	FDASkillCatalog Skills;
	for (const FDASkillSpec& Spec : DASkillPresets::MakeAll())
	{
		Skills.Add(Spec);
	}
	for (const FDAFishSpecies& Fish : FDAFishingLogic::GetSpecies())
	{
		const FString Name = Fish.SpeciesId.ToString();
		TestNotNull(*FString::Printf(TEXT("%s is a known item"), *Name), Catalog.FindItemDefinition(Fish.ItemId));
		TestTrue(*FString::Printf(TEXT("%s lives somewhere"), *Name), Fish.River + Fish.Lake + Fish.Sea > 0.f);
		TestTrue(*FString::Printf(TEXT("%s has a sane count"), *Name), Fish.MinCount >= 1 && Fish.MaxCount >= Fish.MinCount);
		const FName Activity = DASkillActivities::ForGather(Fish.Activity);
		const TArray<FDASkillCatalog::FMatch> Matches = Skills.FindMatches(MakeArrayView(&Activity, 1));
		TestTrue(*FString::Printf(TEXT("%s trains fishing"), *Name), Matches.Num() == 1 && Matches[0].Spec->SkillId == FName(TEXT("Skill_Fishing")));
	}
	TestTrue(TEXT("A rod is a fishing tool"), FDAGatherLogic::HasTool(Catalog, TEXT("Item_FishingRod"), DAItemTags::Item_Tool_Fishing));
	TestFalse(TEXT("A sword is not"), FDAGatherLogic::HasTool(Catalog, TEXT("Item_Sword"), DAItemTags::Item_Tool_Fishing));
	for (const TCHAR* Recipe : {TEXT("Recipe_FishingRod"), TEXT("Recipe_RoastFish"), TEXT("Recipe_SmokeFish")})
	{
		TestNotNull(Recipe, Catalog.FindRecipeDefinition(Recipe));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFishingPickTest, "DA.Livelihoods.Fishing.WaterHourSeasonAndSkillDecideTheCatch", DALivelihoodTests::Flags)
bool FDAFishingPickTest::RunTest(const FString& Parameters)
{
	using DAFishingTests::Share;
	const FDAFishingConditions Noon;
	FDAFishingConditions Night;
	Night.Phase = EDADayPhase::Night;
	FDAFishingConditions Autumn;
	Autumn.Season = EDASeason::Autumn;

	for (const EDAFishingWater Water : {EDAFishingWater::River, EDAFishingWater::Lake, EDAFishingWater::Sea})
	{
		for (const float Roll : {0.f, 0.5f, 1.f})
		{
			const FDAFishSpecies* Fish = FDAFishingLogic::PickSpecies(Water, Noon, 0.f, Roll);
			TestTrue(TEXT("A beginner always hooks something that lives there"), Fish && Fish->SkillLevel == 0 && Fish->GetCommonness(Water) > 0.f);
		}
	}
	TestEqual(TEXT("No herring in a river"), Share(EDAFishingWater::River, Noon, 100.f, TEXT("Herring")), 0.f);
	TestEqual(TEXT("No salmon for a beginner"), Share(EDAFishingWater::River, Autumn, 10.f, TEXT("Salmon")), 0.f);
	TestTrue(TEXT("A master can land one"), Share(EDAFishingWater::River, Noon, 70.f, TEXT("Salmon")) > 0.f);
	TestTrue(TEXT("Salmon run in autumn"), Share(EDAFishingWater::River, Autumn, 70.f, TEXT("Salmon")) > 2.f * Share(EDAFishingWater::River, Noon, 70.f, TEXT("Salmon")));
	TestTrue(TEXT("Eels move at night"), Share(EDAFishingWater::Lake, Night, 30.f, TEXT("Eel")) > 2.f * Share(EDAFishingWater::Lake, Noon, 30.f, TEXT("Eel")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFishingBiteTest, "DA.Livelihoods.Fishing.BitesAndStock", DALivelihoodTests::Flags)
bool FDAFishingBiteTest::RunTest(const FString& Parameters)
{
	const FDAFishingConditions Noon;
	FDAFishingConditions Dawn;
	Dawn.Phase = EDADayPhase::Dawn;
	FDAFishingConditions Rain;
	Rain.Rain = 0.6f;
	FDAFishingConditions Storm;
	Storm.Rain = 1.f;
	Storm.Lightning = 0.8f;
	TestTrue(TEXT("Fish bite best at dawn"), FDAFishingLogic::Eagerness(Dawn) > FDAFishingLogic::Eagerness(Noon));
	TestTrue(TEXT("Soft rain helps"), FDAFishingLogic::Eagerness(Rain) > FDAFishingLogic::Eagerness(Noon));
	TestTrue(TEXT("Thunder does not"), FDAFishingLogic::Eagerness(Storm) < FDAFishingLogic::Eagerness(Noon));
	TestTrue(TEXT("A better rod is quicker"), FDAFishingLogic::SecondsToBite(Noon, 1.5f, 0.5f) < FDAFishingLogic::SecondsToBite(Noon, 1.f, 0.5f));
	for (const float Roll : {-1.f, 0.f, 1.f, 2.f})
	{
		const float Seconds = FDAFishingLogic::SecondsToBite(Storm, 0.f, Roll);
		TestTrue(TEXT("The wait is always bearable"), Seconds >= 3.f && Seconds <= 45.f);
	}

	FDAFishStock Stock;
	Stock.Fish = 2.0;
	Stock.AsOfHours = 10.0;
	FDAFishingLogic::Restock(Stock, 12.0, 2.0, 14.0);
	TestEqual(TEXT("Two fish back in four hours"), Stock.Fish, 4.0, 0.0001);
	FDAFishingLogic::Restock(Stock, 12.0, 2.0, 1000.0);
	TestEqual(TEXT("Never more than it holds"), Stock.Fish, 12.0, 0.0001);
	FDAFishingLogic::Restock(Stock, 12.0, 2.0, 5.0);
	TestEqual(TEXT("A clock that steps back loses nothing"), Stock.Fish, 12.0, 0.0001);
	return true;
}

#endif
