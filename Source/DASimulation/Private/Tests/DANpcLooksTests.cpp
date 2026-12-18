// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for NPC looks: reading NpcLooks.json and picking a look by faction, trade and sex. No world, no assets.
// Run: Automation RunTests DA.Simulation.NpcBody.Looks

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SimulationNpc/DANpcLooks.h"

namespace DANpcLooksTests
{
	const TCHAR* SampleJson = TEXT(R"json({
		"FemaleBody": "Quinn", "MaleBody": "Manny",
		"Rules": [
			{ "Role": "Soldier", "Looks": [ { "Outfit": [ "/Game/Pack/{Body}/Helm.Helm" ] } ] },
			{ "Faction": "Faction_Wyrdkin", "Role": "Soldier", "Looks": [ { "Outfit": [ "/Game/Pack/{Body}/Wolf.Wolf" ] } ] },
			{ "Faction": "Wyrdkin", "Looks": [ { "Sex": "Female", "Mesh": "/Game/Pack/Body_F.Body_F" } ] },
			{ "Role": "Cook", "Looks": [ { "Weight": 0, "Outfit": [ "/Game/Pack/Never.Never" ] } ] }
		]
	})json");

	TArray<FDANpcBodyLook> DefaultBodies()
	{
		FDANpcBodyLook Manny;
		Manny.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Template/Manny.Manny")));
		Manny.Sex = EDANpcLookSex::Male;
		FDANpcBodyLook Quinn;
		Quinn.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Template/Quinn.Quinn")));
		Quinn.Sex = EDANpcLookSex::Female;
		return { Manny, Quinn };
	}

	bool OutfitHas(const FDANpcResolvedLook& Look, const TCHAR* Path)
	{
		return Look.Outfit.ContainsByPredicate([Path](const TSoftObjectPtr<USkeletalMesh>& Piece) { return Piece.ToString() == Path; });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcLooksParseTest, "DA.Simulation.NpcBody.Looks.ParseFile",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcLooksParseTest::RunTest(const FString& Parameters)
{
	TArray<FDANpcLookRule> Rules;
	FString Error;
	TestTrue(TEXT("Sample parses"), FDANpcLooks::ParseJson(DANpcLooksTests::SampleJson, Rules, Error));
	TestEqual(TEXT("Four rules"), Rules.Num(), 4);
	if (Rules.Num() == 4)
	{
		TestEqual(TEXT("{Body} look splits into one per sex"), Rules[0].Looks.Num(), 2);
		TestTrue(TEXT("Female copy uses FemaleBody"), Rules[0].Looks[0].Sex == EDANpcLookSex::Female
			&& Rules[0].Looks[0].Outfit[0].ToString() == TEXT("/Game/Pack/Quinn/Helm.Helm"));
		TestTrue(TEXT("Male copy uses MaleBody"), Rules[0].Looks[1].Sex == EDANpcLookSex::Male
			&& Rules[0].Looks[1].Outfit[0].ToString() == TEXT("/Game/Pack/Manny/Helm.Helm"));
		TestEqual(TEXT("A look without {Body} stays one look"), Rules[2].Looks.Num(), 1);
	}

	TestFalse(TEXT("Not an object"), FDANpcLooks::ParseJson(TEXT("[1,2]"), Rules, Error));
	TestFalse(TEXT("Unknown sex refused"), FDANpcLooks::ParseJson(
		TEXT(R"({"Rules":[{"Role":"Cook","Looks":[{"Sex":"Neither","Outfit":["/Game/A.A"]}]}]})"), Rules, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcLooksResolveTest, "DA.Simulation.NpcBody.Looks.MostSpecificRuleWins",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcLooksResolveTest::RunTest(const FString& Parameters)
{
	using namespace DANpcLooksTests;
	TArray<FDANpcLookRule> Rules;
	FString Error;
	FDANpcLooks::ParseJson(SampleJson, Rules, Error);
	const TArray<FDANpcBodyLook> Bodies = DefaultBodies();
	const FName Soldier(TEXT("Soldier"));

	const FDANpcResolvedLook SteppeMan = FDANpcLooks::Resolve(Rules, Bodies, 11, TEXT("Faction_SteppeHosts"), Soldier, EDANpcSex::Male);
	TestTrue(TEXT("Any-faction soldier rule for other factions"), OutfitHas(SteppeMan, TEXT("/Game/Pack/Manny/Helm.Helm")));
	TestEqual(TEXT("Clothes go over the default male body"), SteppeMan.Mesh.ToString(), FString(TEXT("/Game/Template/Manny.Manny")));

	const FDANpcResolvedLook BarrowWoman = FDANpcLooks::Resolve(Rules, Bodies, 12, TEXT("Faction_Wyrdkin"), Soldier, EDANpcSex::Female);
	TestTrue(TEXT("Faction + trade beats trade alone"), OutfitHas(BarrowWoman, TEXT("/Game/Pack/Quinn/Wolf.Wolf")));
	TestEqual(TEXT("Female soldier on the default female body"), BarrowWoman.Mesh.ToString(), FString(TEXT("/Game/Template/Quinn.Quinn")));

	const FDANpcResolvedLook BarrowTanner = FDANpcLooks::Resolve(Rules, Bodies, 13, TEXT("Wyrdkin"), TEXT("Tanner"), EDANpcSex::Female);
	TestEqual(TEXT("Faction-only rule for a trade with no rule"), BarrowTanner.Mesh.ToString(), FString(TEXT("/Game/Pack/Body_F.Body_F")));

	const FDANpcResolvedLook BarrowMan = FDANpcLooks::Resolve(Rules, Bodies, 14, TEXT("Wyrdkin"), TEXT("Tanner"), EDANpcSex::Male);
	TestEqual(TEXT("No look fits his sex: any look of the rule is used"), BarrowMan.Mesh.ToString(), FString(TEXT("/Game/Pack/Body_F.Body_F")));

	const FDANpcResolvedLook Cook = FDANpcLooks::Resolve(Rules, Bodies, 15, TEXT("Faction_EmberCrown"), TEXT("Cook"), EDANpcSex::Male);
	TestEqual(TEXT("Weight 0 looks are never used"), Cook.Outfit.Num(), 0);
	TestEqual(TEXT("...so the default body shows"), Cook.Mesh.ToString(), FString(TEXT("/Game/Template/Manny.Manny")));

	TestEqual(TEXT("Same NPC, same look"),
		FDANpcLooks::Resolve(Rules, Bodies, 99, TEXT("Wyrdkin"), Soldier, EDANpcSex::Male).Outfit.Num(),
		FDANpcLooks::Resolve(Rules, Bodies, 99, TEXT("Wyrdkin"), Soldier, EDANpcSex::Male).Outfit.Num());
	return true;
}

#endif
