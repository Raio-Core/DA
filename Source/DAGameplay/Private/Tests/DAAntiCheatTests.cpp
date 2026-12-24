// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the anti-cheat report ring. No world needed. The checks themselves are stubs for now.
// Run: Window > Test Automation, filter "DA.Gameplay.AntiCheat".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AntiCheat/DAAntiCheatTypes.h"

namespace DAAntiCheatTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDACheatReport Report(double Measured)
	{
		FDACheatReport Out;
		Out.Measured = Measured;
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACheatReportRingTest, "DA.Gameplay.AntiCheat.ReportRing", DAAntiCheatTests::TestFlags)
bool FDACheatReportRingTest::RunTest(const FString& Parameters)
{
	using DAAntiCheatTests::Report;

	FDACheatReportRing Ring;
	Ring.Push(Report(1.0));
	TestEqual(TEXT("Nothing is kept before Reset"), Ring.Num(), 0);
	TestEqual(TEXT("Reading an empty ring gives nothing"), Ring.GetNewest(5).Num(), 0);

	Ring.Reset(3);
	Ring.Push(Report(1.0));
	Ring.Push(Report(2.0));
	TArray<FDACheatReport> Newest = Ring.GetNewest(10);
	if (TestEqual(TEXT("Two reports in a ring of three"), Newest.Num(), 2))
	{
		TestEqual(TEXT("Newest first while filling"), Newest[0].Measured, 2.0);
		TestEqual(TEXT("Oldest last while filling"), Newest[1].Measured, 1.0);
	}

	Ring.Push(Report(3.0));
	Ring.Push(Report(4.0));
	Ring.Push(Report(5.0));
	Newest = Ring.GetNewest(10);
	if (TestEqual(TEXT("Never more than its capacity"), Newest.Num(), 3))
	{
		TestEqual(TEXT("Newest first after wrapping"), Newest[0].Measured, 5.0);
		TestEqual(TEXT("Middle after wrapping"), Newest[1].Measured, 4.0);
		TestEqual(TEXT("The oldest two were replaced"), Newest[2].Measured, 3.0);
	}
	TestEqual(TEXT("Replaced reports still count"), Ring.GetTotalPushed(), static_cast<int64>(5));
	TestEqual(TEXT("Asks for fewer, gets fewer"), Ring.GetNewest(1).Num(), 1);

	Ring.Reset(0);
	TestEqual(TEXT("Reset empties it"), Ring.Num(), 0);
	TestEqual(TEXT("There is always room for one"), Ring.GetCapacity(), 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
