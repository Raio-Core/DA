// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "Crafting/DACatalystAndSalvage.h"
#include "Math/RandomStream.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMonsterCatalystsTest, "DA.Gameplay.Crafting.MonsterCatalysts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAMonsterCatalystsTest::RunTest(const FString& Parameters)
{
	FRandomStream FailStream(2);
	FDACraftCatalyst FailedDrop;
	TestFalse(TEXT("High tier monster with negative hunter mod fails rare drop"),
		FDACatalystAndSalvageLogic::RollMonsterCatalystDrop(
			EDACatalystSourceKind::RootrotCore, 5, -10, TEXT("Mira"), FailStream, FailedDrop));

	FRandomStream PassStream(14);
	FDACraftCatalyst Drop;
	TestTrue(TEXT("Skilled hunter harvests Rootrot catalyst"),
		FDACatalystAndSalvageLogic::RollMonsterCatalystDrop(
			EDACatalystSourceKind::RootrotCore, 3, 18, TEXT("Mira"), PassStream, Drop));
	TestEqual(TEXT("Rootrot core grants Trait_Blightbane"), Drop.TraitTag, FName(TEXT("Trait_Blightbane")));
	TestTrue(TEXT("Quality bonus in 1..6"), Drop.QualityBonus >= 1 && Drop.QualityBonus <= 6);
	TestEqual(TEXT("Hunter provenance recorded"), Drop.HarvestedBy, FString(TEXT("Mira")));

	const FDACatalystCraftOutcome Crafted = FDACatalystAndSalvageLogic::CraftWithCatalyst(
		12, Drop, 10, TEXT("Aldric"), PassStream);
	TestTrue(TEXT("Catalyst + skill reaches Masterwork"), Crafted.bMasterwork);
	TestEqual(TEXT("Trait applied to forged gear"), Crafted.AppliedTraitTag, FName(TEXT("Trait_Blightbane")));
	TestTrue(TEXT("Provenance names both smith and hunter"),
		Crafted.ProvenanceLabel.Contains(TEXT("Aldric")) && Crafted.ProvenanceLabel.Contains(TEXT("Mira")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAOutlawSalvageTest, "DA.Gameplay.Crafting.OutlawSalvage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAOutlawSalvageTest::RunTest(const FString& Parameters)
{
	FRandomStream Stream(7);
	const FDASalvageYield GoodSalvage = FDACatalystAndSalvageLogic::SalvageBrokenGear(
		FName(TEXT("iron_ingot")), 4, 15, Stream);
	TestEqual(TEXT("Material matches iron_ingot"), GoodSalvage.RawMaterialId, FName(TEXT("iron_ingot")));
	TestTrue(TEXT("Skilled smelter yields >= 5 scrap ingots"), GoodSalvage.Quantity >= 5);

	const FDASalvageYield PoorSalvage = FDACatalystAndSalvageLogic::SalvageBrokenGear(
		FName(TEXT("iron_ingot")), 4, -10, Stream);
	TestEqual(TEXT("Failed salvage still yields half base scrap"), PoorSalvage.Quantity, 2);
	return true;
}

#endif
