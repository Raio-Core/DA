// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "World/DAFableRenownAndCraftQuality.h"
#include "Math/RandomStream.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAFableRenownAndTitlesTest, "DA.Gameplay.World.FableRenownAndTitles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAFableRenownAndTitlesTest::RunTest(const FString& Parameters)
{
	FDAFableReputation Hero;
	FDAFableRenownAndCraftLogic::RecordDeed(Hero, 80.f, 350.f, FName("SlayRootrot"));
	TestEqual(TEXT("Hero earns Beacon of the Reach title"), Hero.EarnedTitle, FString(TEXT("Beacon of the Reach")));
	TestTrue(TEXT("Hero gets merchant goodwill discount"),
		FDAFableRenownAndCraftLogic::ComputeMerchantPriceMultiplier(Hero) < 0.95f);

	FDAFableReputation Villain;
	FDAFableRenownAndCraftLogic::RecordDeed(Villain, -80.f, 120.f, FName("RobCaravan"));
	TestEqual(TEXT("Villain earns Barrow Scourge title"), Villain.EarnedTitle, FString(TEXT("Barrow Scourge")));
	TestTrue(TEXT("Villain pays merchant surcharge"),
		FDAFableRenownAndCraftLogic::ComputeMerchantPriceMultiplier(Villain) > 1.05f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAD20CraftQualityTest, "DA.Gameplay.Crafting.D20CraftQuality",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAD20CraftQualityTest::RunTest(const FString& Parameters)
{
	FRandomStream MasterStream(15);
	const FDACraftQualityResult Master = FDAFableRenownAndCraftLogic::RollCraftQuality(
		20, 10, TEXT("Aldric"), MasterStream);
	TestEqual(TEXT("High skill beats DC+10 for Masterwork"), Master.Tier, EDACraftQualityTier::Masterwork);
	TestTrue(TEXT("Masterwork multiplier is 1.25x"), FMath::IsNearlyEqual(Master.StatAndValueMultiplier, 1.25f, 0.001f));
	TestTrue(TEXT("MakersStamp includes crafter name"), Master.MakersStamp.Contains(TEXT("Aldric")));

	FRandomStream CrudeStream(3);
	const FDACraftQualityResult Crude = FDAFableRenownAndCraftLogic::RollCraftQuality(
		-5, 30, TEXT("Novice"), CrudeStream);
	TestEqual(TEXT("Failed roll produces Crude tier"), Crude.Tier, EDACraftQualityTier::Crude);
	TestTrue(TEXT("Crude multiplier is 0.85x"), FMath::IsNearlyEqual(Crude.StatAndValueMultiplier, 0.85f, 0.001f));
	return true;
}

#endif
