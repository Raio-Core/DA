// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "World/DATavernDiceTable.h"
#include "World/DADowsing.h"
#include "Math/RandomStream.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATavernDiceTableLogicTest, "DA.Gameplay.World.TavernDiceTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDATavernDiceTableLogicTest::RunTest(const FString& Parameters)
{
	FRandomStream Stream(42);
	const FDATavernDiceRoundResult Insufficient = FDATavernDiceLogic::PlayRound(5, 10, Stream);
	TestFalse(TEXT("Insufficient coin refuses wager"), Insufficient.bValid);

	int64 Bank = 100;
	for (int32 i = 0; i < 20; ++i)
	{
		const FDATavernDiceRoundResult Round = FDATavernDiceLogic::PlayRound(Bank, 10, Stream);
		TestTrue(TEXT("Valid round executes"), Round.bValid);
		TestTrue(TEXT("Player 2d6 in 2..12"), Round.PlayerRoll >= 2 && Round.PlayerRoll <= 12);
		TestTrue(TEXT("House 2d6 in 2..12"), Round.HouseRoll >= 2 && Round.HouseRoll <= 12);
		TestTrue(TEXT("Delta matches roll comparison"),
			(Round.PlayerRoll > Round.HouseRoll && Round.CoinDelta == 10)
			|| (Round.PlayerRoll < Round.HouseRoll && Round.CoinDelta == -10)
			|| (Round.PlayerRoll == Round.HouseRoll && Round.CoinDelta == 0));
		Bank += Round.CoinDelta;
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADowsingRodSearchTest, "DA.Gameplay.World.DowsingRodSearch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDADowsingRodSearchTest::RunTest(const FString& Parameters)
{
	const FDADowsingReading OutOfRange = FDADowsingLogic::EvaluateBearing(FVector::ZeroVector, FVector(15000.f, 0.f, 0.f), 10000.f);
	TestFalse(TEXT("Target beyond max range is not sensed"), OutOfRange.bInRange);
	TestEqual(TEXT("Out of range hint"), OutOfRange.CompassHint, FString(TEXT("No Signal")));

	const FDADowsingReading NorthEast = FDADowsingLogic::EvaluateBearing(FVector::ZeroVector, FVector(2000.f, 2000.f, 0.f), 10000.f);
	TestTrue(TEXT("Target within range is sensed"), NorthEast.bInRange);
	TestTrue(TEXT("Signal strength > 0.7 at ~2828cm"), NorthEast.SignalStrength > 0.7f);
	TestEqual(TEXT("Compass bearing is North-East"), NorthEast.CompassHint, FString(TEXT("North-East")));

	const FDADowsingReading Underfoot = FDADowsingLogic::EvaluateBearing(FVector::ZeroVector, FVector(100.f, 50.f, 0.f), 10000.f);
	TestEqual(TEXT("Close target reports Underfoot"), Underfoot.CompassHint, FString(TEXT("Underfoot")));

	FRandomStream Stream(7);
	TestTrue(TEXT("Skilled dowser senses nearby target"), FDADowsingLogic::CanSenseTarget(15, 500.f, 10000.f, Stream));
	TestFalse(TEXT("Out-of-range target cannot be sensed"), FDADowsingLogic::CanSenseTarget(20, 12000.f, 10000.f, Stream));
	return true;
}

#endif
