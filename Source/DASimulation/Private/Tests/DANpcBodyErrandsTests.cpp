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

	// On a daily routine an idle NPC goes where its activity is; what the simulation spends time on still comes first.
	using EActivity = EDANpcRoutineActivity;
	TestTrue(TEXT("Supper at the tavern"), FDANpcBodyErrands::Choose(EDANpcAction::Idle, EActivity::EatAtTavern, false) == EDANpcBodyErrand::Tavern);
	TestTrue(TEXT("Breakfast at home"), FDANpcBodyErrands::Choose(EDANpcAction::Idle, EActivity::EatAtHome, false) == EDANpcBodyErrand::Home);
	TestTrue(TEXT("Prayer"), FDANpcBodyErrands::Choose(EDANpcAction::Idle, EActivity::Pray, true) == EDANpcBodyErrand::Pray);
	TestTrue(TEXT("A feast"), FDANpcBodyErrands::Choose(EDANpcAction::Idle, EActivity::Festival, false) == EDANpcBodyErrand::Festival);
	TestTrue(TEXT("Own time: the market after trading"), FDANpcBodyErrands::Choose(EDANpcAction::Idle, EActivity::Free, true) == EDANpcBodyErrand::Market);
	TestTrue(TEXT("Own time: a stroll"), FDANpcBodyErrands::Choose(EDANpcAction::Idle, EActivity::Free, false) == EDANpcBodyErrand::Wander);
	TestTrue(TEXT("Finishing a craft at suppertime"), FDANpcBodyErrands::Choose(EDANpcAction::Working, EActivity::EatAtTavern, false) == EDANpcBodyErrand::Work);
	TestTrue(TEXT("No routine: as before"), FDANpcBodyErrands::Choose(EDANpcAction::Idle, EActivity::None, false) == EDANpcBodyErrand::Wander);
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

	FDANpcRegionPlaces Town = Home;
	Town.TavernCentre = Centre + FVector(500.0, 0.0, 0.0);
	Town.TavernRadius = 300.f;
	FVector Where = FVector::ZeroVector;
	float Around = 0.f;
	TestTrue(TEXT("The tavern is a gathering place"), Town.GetGathering(EDANpcBodyErrand::Tavern, Where, Around));
	TestEqual(TEXT("...where the settlement put it"), Where, Town.TavernCentre);
	TestTrue(TEXT("No chapel set"), Town.GetGathering(EDANpcBodyErrand::Pray, Where, Around));
	TestEqual(TEXT("...the market square stands in, not the world origin"), Where, Town.MarketCentre);
	TestFalse(TEXT("Work is not a gathering"), Town.GetGathering(EDANpcBodyErrand::Work, Where, Around));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcBodyGatheringTest, "DA.Simulation.NpcBody.Errands.AnswerCall",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDANpcBodyGatheringTest::RunTest(const FString& Parameters)
{
	FDANpcGathering Call;
	Call.Serial = 1;
	TestTrue(TEXT("Strollers come"), FDANpcBodyErrands::AnswerCall(EDANpcBodyErrand::Wander, Call, 5) == EDANpcBodyErrand::Gather);
	TestTrue(TEXT("So do people at the market"), FDANpcBodyErrands::AnswerCall(EDANpcBodyErrand::Market, Call, 5) == EDANpcBodyErrand::Gather);
	TestTrue(TEXT("Workers stay unless called"), FDANpcBodyErrands::AnswerCall(EDANpcBodyErrand::Work, Call, 5) == EDANpcBodyErrand::Work);
	TestTrue(TEXT("Sleepers stay unless called"), FDANpcBodyErrands::AnswerCall(EDANpcBodyErrand::Home, Call, 5) == EDANpcBodyErrand::Home);
	Call.bFromWork = true;
	Call.bFromHome = true;
	TestTrue(TEXT("Workers called"), FDANpcBodyErrands::AnswerCall(EDANpcBodyErrand::Work, Call, 5) == EDANpcBodyErrand::Gather);
	TestTrue(TEXT("Sleepers called"), FDANpcBodyErrands::AnswerCall(EDANpcBodyErrand::Home, Call, 5) == EDANpcBodyErrand::Gather);

	Call.Share = 0.4f;
	int32 Came = 0;
	int32 Changed = 0;
	FDANpcGathering Next = Call;
	Next.Serial = 2;
	for (uint64 Seed = 1; Seed <= 1000; ++Seed)
	{
		const EDANpcBodyErrand Answer = FDANpcBodyErrands::AnswerCall(EDANpcBodyErrand::Wander, Call, Seed);
		Came += Answer == EDANpcBodyErrand::Gather ? 1 : 0;
		Changed += Answer != FDANpcBodyErrands::AnswerCall(EDANpcBodyErrand::Wander, Next, Seed) ? 1 : 0;
	}
	TestTrue(TEXT("About the asked share comes"), Came > 340 && Came < 460);
	TestTrue(TEXT("Not the same people every time"), Changed > 300);
	Call.Share = 0.f;
	TestTrue(TEXT("Nobody"), FDANpcBodyErrands::AnswerCall(EDANpcBodyErrand::Wander, Call, 5) == EDANpcBodyErrand::Wander);

	const FVector Centre(100.0, 200.0, 30.0);
	bool bInRing = true;
	for (uint64 Seed = 1; Seed <= 200; ++Seed)
	{
		const double Distance = FVector::Dist2D(FDANpcBodyErrands::PointInRing(Centre, 300.f, 900.f, Seed, 1), Centre);
		bInRing &= Distance >= 299.99 && Distance <= 900.01;
	}
	TestTrue(TEXT("Everyone stands in the ring, clear of the middle"), bInRing);
	return true;
}

#endif
