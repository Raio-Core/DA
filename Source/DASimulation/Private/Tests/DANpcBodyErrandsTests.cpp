// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the rules that pick where an NPC body walks. No world needed.
// Run: Automation RunTests DA.Simulation.NpcBody.Errands

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SimulationNpc/DANpcBodyErrands.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcBodyErrandChoiceTest, "DA.Simulation.NpcBody.Errands.FollowTheSimulation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcBodyErrandChoiceTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Resting goes home"), FDANpcBodyErrands::Choose(EDANpcAction::Resting, false) == EDANpcBodyErrand::Home);
	TestTrue(TEXT("Working goes to work"), FDANpcBodyErrands::Choose(EDANpcAction::Working, false) == EDANpcBodyErrand::Work);
	TestTrue(TEXT("Idle strolls"), FDANpcBodyErrands::Choose(EDANpcAction::Idle, false) == EDANpcBodyErrand::Wander);
	TestTrue(TEXT("Idle after trading goes to market"), FDANpcBodyErrands::Choose(EDANpcAction::Idle, true) == EDANpcBodyErrand::Market);
	TestTrue(TEXT("Work wins over a market visit"), FDANpcBodyErrands::Choose(EDANpcAction::Working, true) == EDANpcBodyErrand::Work);
	TestTrue(TEXT("Rest wins over a market visit"), FDANpcBodyErrands::Choose(EDANpcAction::Resting, true) == EDANpcBodyErrand::Home);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcBodyErrandPointsTest, "DA.Simulation.NpcBody.Errands.PointsInDisc",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcBodyErrandPointsTest::RunTest(const FString& Parameters)
{
	const FVector Centre(1000.0, -2000.0, 350.0);
	const float Radius = 1500.f;
	bool bAllInside = true;
	bool bAllKeepZ = true;
	TSet<FVector> Distinct;
	for (uint64 Salt = 0; Salt < 200; ++Salt)
	{
		const FVector Point = FDANpcBodyErrands::PointInDisc(Centre, Radius, 42, Salt);
		bAllInside &= FVector::Dist2D(Point, Centre) <= Radius + 0.01;
		bAllKeepZ &= FMath::IsNearlyEqual(Point.Z, Centre.Z);
		Distinct.Add(Point);
	}
	TestTrue(TEXT("Every point is inside the disc"), bAllInside);
	TestTrue(TEXT("Points keep the centre's height (the ground trace fixes it)"), bAllKeepZ);
	TestTrue(TEXT("Different salts spread out"), Distinct.Num() > 190);
	TestEqual(TEXT("Same seed and salt, same point (a worker's fixed spot)"),
		FDANpcBodyErrands::PointInDisc(Centre, Radius, 7, 1), FDANpcBodyErrands::PointInDisc(Centre, Radius, 7, 1));
	TestTrue(TEXT("Different NPCs get different work spots"),
		FDANpcBodyErrands::PointInDisc(Centre, Radius, 7, 1) != FDANpcBodyErrands::PointInDisc(Centre, Radius, 8, 1));
	TestEqual(TEXT("Zero radius is the centre"), FDANpcBodyErrands::PointInDisc(Centre, 0.f, 9, 3), Centre);

	const FDANpcRegionPlaces Home = FDANpcRegionPlaces::AroundHome(Centre, 800.f);
	TestEqual(TEXT("No settlement: work at home"), Home.WorkCentre, Centre);
	TestEqual(TEXT("No settlement: stroll near home"), Home.WanderRadius, 800.f);
	return true;
}

#endif
