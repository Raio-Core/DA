// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DAEconomyLedger.h"
#include "Economy/DAEconomySubsystem.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace DAEconomyDashboardTests
{
	static constexpr EAutomationTestFlags TestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEconomyLedgerWindowTest, "DA.Gameplay.Economy.Dashboard.LedgerWindow", DAEconomyDashboardTests::TestFlags)
bool FDAEconomyLedgerWindowTest::RunTest(const FString& Parameters)
{
	FDAEconomyLedger Ledger;
	Ledger.RecordFaucet(TEXT("QuestReward"), 500);
	Ledger.RecordFaucet(TEXT("MonsterDrop"), 200);
	Ledger.RecordFaucet(TEXT("Invalid"), -100);
	Ledger.RecordSink(TEXT("MarketTax"), 150);
	Ledger.RecordSink(TEXT("Repair"), 50);
	Ledger.RecordWage(320);

	TestEqual(TEXT("Window faucets"), Ledger.GetWindowFaucets(), 700LL);
	TestEqual(TEXT("Window sinks"), Ledger.GetWindowSinks(), 200LL);
	TestEqual(TEXT("Window wages"), Ledger.GetWindowWages(), 320LL);

	const FDAEconomySnapshot Snap = Ledger.BuildSnapshot(1000, 2500, 500, 0, 150, FDateTime(2026, 12, 22, 8, 0, 0));
	TestEqual(TEXT("Total coin supply"), Snap.GetTotalCoinSupply(), 4000LL);
	TestEqual(TEXT("Net flow"), Snap.GetNetFlow(), 500LL);

	const FString Summary = Snap.FormatSummary(2);
	TestTrue(TEXT("Summary mentions Supply=4000"), Summary.Contains(TEXT("Supply=4000")));
	TestTrue(TEXT("Summary mentions QuestReward=500"), Summary.Contains(TEXT("QuestReward=500")));
	TestTrue(TEXT("Summary mentions Wages=320"), Summary.Contains(TEXT("Wages=320")));

	Ledger.ResetWindow();
	TestEqual(TEXT("Window faucets reset"), Ledger.GetWindowFaucets(), 0LL);
	TestEqual(TEXT("Window sinks reset"), Ledger.GetWindowSinks(), 0LL);
	TestEqual(TEXT("Window wages reset"), Ledger.GetWindowWages(), 0LL);
	TestEqual(TEXT("Lifetime faucets preserved"), Ledger.GetLifetimeFaucets(), 700LL);
	TestEqual(TEXT("Lifetime sinks preserved"), Ledger.GetLifetimeSinks(), 200LL);
	TestEqual(TEXT("Lifetime wages preserved"), Ledger.GetLifetimeWages(), 320LL);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEconomySubsystemFlushTest, "DA.Gameplay.Economy.Dashboard.SubsystemFlush", DAEconomyDashboardTests::TestFlags)
bool FDAEconomySubsystemFlushTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("Test world created"), World);
	if (!World)
	{
		return false;
	}

	UDAEconomySubsystem* Econ = UDAEconomySubsystem::Get(World);
	TestNotNull(TEXT("Economy subsystem exists"), Econ);
	if (Econ)
	{
		Econ->RecordFaucet(TEXT("Bounty"), 1200);
		Econ->RecordSink(TEXT("Upkeep"), 300);
		Econ->RecordWage(450);

		const FDAEconomySnapshot Live = Econ->CaptureSnapshot();
		TestEqual(TEXT("Live faucets"), Live.TotalFaucets, 1200LL);
		TestEqual(TEXT("Live sinks"), Live.TotalSinks, 300LL);
		TestEqual(TEXT("Live wages"), Live.WagesPaid, 450LL);

		const FDAEconomySnapshot Flushed = Econ->FlushHourlyLog();
		TestEqual(TEXT("Flushed net flow"), Flushed.GetNetFlow(), 900LL);
		TestEqual(TEXT("History has 1 snapshot"), Econ->GetHourlyHistory().Num(), 1);
		TestEqual(TEXT("Window reset after flush"), Econ->CaptureSnapshot().TotalFaucets, 0LL);
	}

	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
