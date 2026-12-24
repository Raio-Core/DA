// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// When town bells ring, how they swing, and the tolls a new bell comes with. No world needed.
// Run: Automation RunTests DA.Livelihoods.Bell

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Towns/DABellLogic.h"

namespace DATownBellTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr double Late = 0.25;

	FDABellToll Make(EDABellTrigger Trigger)
	{
		FDABellToll Toll;
		Toll.Trigger = Trigger;
		return Toll;
	}

	bool Due(const FDABellToll& Toll, double Before, double Now)
	{
		return FDABellLogic::IsDue(Toll, FDABellMoment{Before, 0.f}, FDABellMoment{Now, 0.f}, Late);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABellClockTest, "DA.Livelihoods.Bell.Clock", DATownBellTests::Flags)
bool FDABellClockTest::RunTest(const FString& Parameters)
{
	using namespace DATownBellTests;
	FDABellToll Noon = Make(EDABellTrigger::AtHour);
	Noon.Hour = 12.f;
	TestTrue(TEXT("Rings as noon passes"), Due(Noon, 11.99, 12.01));
	TestTrue(TEXT("Rings on noon exactly"), Due(Noon, 11.99, 12.0));
	TestFalse(TEXT("Not a second time"), Due(Noon, 12.0, 12.02));
	TestFalse(TEXT("Not before"), Due(Noon, 11.0, 11.01));
	TestTrue(TEXT("Every day"), Due(Noon, 24.0 * 5 + 11.99, 24.0 * 5 + 12.01));
	TestFalse(TEXT("A skip from morning to evening misses it"), Due(Noon, 8.0, 18.0));
	TestTrue(TEXT("A skip landing just after noon does not"), Due(Noon, 8.0, 12.1));
	TestFalse(TEXT("A clock set back rings nothing"), Due(Noon, 12.5, 11.5));

	Noon.EveryDays = 7;
	TestTrue(TEXT("Weekly: the first day"), Due(Noon, 11.99, 12.01));
	TestFalse(TEXT("Weekly: not the second"), Due(Noon, 35.99, 36.01));
	TestTrue(TEXT("Weekly: the eighth"), Due(Noon, 24.0 * 7 + 11.99, 24.0 * 7 + 12.01));
	Noon.bEnabled = false;
	TestFalse(TEXT("Switched off"), Due(Noon, 11.99, 12.01));

	FDABellToll Hourly = Make(EDABellTrigger::EveryHour);
	Hourly.FirstHour = 7;
	Hourly.LastHour = 20;
	int32 Rung = 0;
	for (int32 Step = 0; Step < 24 * 60; ++Step)
	{
		Rung += Due(Hourly, Step / 60.0, (Step + 1) / 60.0) ? 1 : 0;
	}
	TestEqual(TEXT("Seven in the morning to eight in the evening is fourteen peals a day"), Rung, 14);
	TestFalse(TEXT("Silent at night"), Due(Hourly, 2.99, 3.01));
	Hourly.FirstHour = 21;
	Hourly.LastHour = 4;
	TestTrue(TEXT("A night watch rings past midnight"), Due(Hourly, 26.99, 27.01));
	TestFalse(TEXT("And not at noon"), Due(Hourly, 11.99, 12.01));

	TestFalse(TEXT("An arrival is not the clock's business"), Due(Make(EDABellTrigger::PlayerArrives), 11.99, 12.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABellSunTest, "DA.Livelihoods.Bell.Sun", DATownBellTests::Flags)
bool FDABellSunTest::RunTest(const FString& Parameters)
{
	using namespace DATownBellTests;
	const FDABellToll Dawn = Make(EDABellTrigger::SunRises);
	const FDABellToll Dusk = Make(EDABellTrigger::SunSets);
	const FDABellMoment Below{6.0, -0.1f};
	const FDABellMoment Above{6.01, 0.1f};
	TestTrue(TEXT("Dawn rings as the sun comes up"), FDABellLogic::IsDue(Dawn, Below, Above, Late));
	TestFalse(TEXT("Dusk does not"), FDABellLogic::IsDue(Dusk, Below, Above, Late));
	const FDABellMoment High{18.0, 0.1f};
	const FDABellMoment Low{18.01, -0.1f};
	TestTrue(TEXT("Dusk rings as it goes down"), FDABellLogic::IsDue(Dusk, High, Low, Late));
	TestFalse(TEXT("Dawn does not"), FDABellLogic::IsDue(Dawn, High, Low, Late));
	TestFalse(TEXT("A skip from night to noon does not ring dawn at noon"), FDABellLogic::IsDue(Dawn, Below, FDABellMoment{12.0, 50.f}, Late));
	FDABellToll FirstLight = Dawn;
	FirstLight.SunDegrees = -6.f;
	TestTrue(TEXT("First light comes earlier"), FDABellLogic::IsDue(FirstLight, FDABellMoment{5.3, -6.1f}, FDABellMoment{5.31, -5.9f}, Late));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABellPealTest, "DA.Livelihoods.Bell.Peal", DATownBellTests::Flags)
bool FDABellPealTest::RunTest(const FString& Parameters)
{
	FDABellToll Toll;
	Toll.Strikes = 7;
	TestEqual(TEXT("A set number of strikes"), FDABellLogic::CountStrikes(Toll, 15.0), 7);
	Toll.bStrikeTheHour = true;
	TestEqual(TEXT("Three o'clock"), FDABellLogic::CountStrikes(Toll, 15.0), 3);
	TestEqual(TEXT("Noon"), FDABellLogic::CountStrikes(Toll, 12.0), 12);
	TestEqual(TEXT("Midnight, days later"), FDABellLogic::CountStrikes(Toll, 72.0), 12);

	TestEqual(TEXT("Silent before the first swing tops out"), FDABellLogic::StrikesBy(0.9, 3, 4.f), 0);
	TestEqual(TEXT("First strike"), FDABellLogic::StrikesBy(1.0, 3, 4.f), 1);
	TestEqual(TEXT("Second strike"), FDABellLogic::StrikesBy(5.0, 3, 4.f), 2);
	TestEqual(TEXT("No more than asked for"), FDABellLogic::StrikesBy(500.0, 3, 4.f), 3);
	TestEqual(TEXT("A clock slightly behind the server's"), FDABellLogic::StrikesBy(-2.0, 3, 4.f), 0);
	TestEqual(TEXT("The ringing ends on the last strike"), FDABellLogic::RingSeconds(3, 4.f), 9.0);

	TestTrue(TEXT("At the top of its swing on a strike"), FMath::IsNearlyEqual(FDABellLogic::SwingDegrees(5.0, 3, 4.f, 20.f, 10.f), 20.f, 0.01f));
	TestEqual(TEXT("Still before"), FDABellLogic::SwingDegrees(0.0, 3, 4.f, 20.f, 10.f), 0.f);
	TestEqual(TEXT("Still after settling"), FDABellLogic::SwingDegrees(19.0, 3, 4.f, 20.f, 10.f), 0.f);
	TestEqual(TEXT("No settling time stops it dead"), FDABellLogic::SwingDegrees(9.0, 3, 4.f, 20.f, 0.f), 0.f);
	float Largest = 0.f;
	float Biggest = 0.f;
	float Last = 0.f;
	for (int32 Step = 0; Step <= 2000; ++Step)
	{
		const float Angle = FDABellLogic::SwingDegrees(Step * 0.01, 3, 4.f, 20.f, 10.f);
		Largest = FMath::Max(Largest, FMath::Abs(Angle));
		Biggest = FMath::Max(Biggest, FMath::Abs(Angle - Last));
		Last = Angle;
	}
	TestTrue(TEXT("Never past its limit"), Largest <= 20.01f);
	TestTrue(TEXT("Never jumps"), Biggest < 0.5f);
	return true;
}

#endif
