// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "Dice/DADndWorldInteractions.h"
#include "World/DADowsing.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADowsingRodSearchTest, "DA.Gameplay.World.DowsingRodSearch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDADowsingRodSearchTest::RunTest(const FString& Parameters)
{
	const FDADowsingReading OutOfRange = FDADowsingLogic::EvaluateBearing(FVector::ZeroVector, FVector(15000.f, 0.f, 0.f), 10000.f);
	TestFalse(TEXT("Target beyond max range is not sensed"), OutOfRange.bInRange);
	TestTrue(TEXT("Out of range says nothing"), OutOfRange.CompassHint.IsEmpty());

	const FDADowsingReading NorthEast = FDADowsingLogic::EvaluateBearing(FVector::ZeroVector, FVector(2000.f, 2000.f, 0.f), 10000.f);
	TestTrue(TEXT("Target within range is sensed"), NorthEast.bInRange);
	TestTrue(TEXT("Signal strength > 0.7 at ~2828cm"), NorthEast.SignalStrength > 0.7f);
	TestEqual(TEXT("Compass bearing is North-East"), NorthEast.CompassHint.ToString(), FString(TEXT("north-east")));

	const FDADowsingReading Underfoot = FDADowsingLogic::EvaluateBearing(FVector::ZeroVector, FVector(100.f, 50.f, 0.f), 10000.f);
	TestEqual(TEXT("Close target reports Underfoot"), Underfoot.CompassHint.ToString(), FString(TEXT("underfoot")));

	FDAWorldDiceRules Rules;
	Rules.DowsingRangeCm = 10000.f;
	Rules.DowsingNearDC = 8;
	Rules.DowsingFarDC = 18;
	Rules.DowsingMaxFinds = 2;
	TestEqual(TEXT("Easy underfoot"), FDADowsingLogic::DifficultyAt(0.f, Rules), 8);
	TestEqual(TEXT("Hard at the end of the range"), FDADowsingLogic::DifficultyAt(10000.f, Rules), 18);

	const TArray<FVector> Targets = {FVector(9000.f, 0.f, 0.f), FVector(1000.f, 0.f, 0.f), FVector(0.f, 3000.f, 0.f), FVector(20000.f, 0.f, 0.f)};
	FDADiceRollResult Roll;
	Roll.Total = 9;
	TArray<FDADowsingReading> Felt = FDADowsingLogic::Sweep(FVector::ZeroVector, Targets, Roll, Rules);
	TestEqual(TEXT("A 9 feels only the nearest"), Felt.Num(), 1);
	Roll.Total = 30;
	Felt = FDADowsingLogic::Sweep(FVector::ZeroVector, Targets, Roll, Rules);
	TestEqual(TEXT("A great roll stops at the most finds allowed"), Felt.Num(), 2);
	TestTrue(TEXT("Nearest first"), Felt.Num() == 2 && Felt[0].DistanceCm < Felt[1].DistanceCm);
	Roll.bCriticalFailure = true;
	TestEqual(TEXT("A natural 1 feels nothing"), FDADowsingLogic::Sweep(FVector::ZeroVector, Targets, Roll, Rules).Num(), 0);
	return true;
}

#endif
