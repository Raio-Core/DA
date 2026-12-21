// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "Loot/DABarrowChest.h"
#include "World/DABuriedBell.h"
#include "Math/RandomStream.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABarrowChestLogicTest, "DA.Gameplay.World.BarrowChestUnlock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDABarrowChestLogicTest::RunTest(const FString& Parameters)
{
	FRandomStream FailStream(1);
	int64 Coins = 0;
	const bool bFail = FDABarrowChestLogic::EvaluateUnlock(30, -5, FailStream, 15, 45, Coins);
	TestFalse(TEXT("DC 30 with -5 modifier fails"), bFail);
	TestEqual(TEXT("Failed unlock awards 0 coins"), Coins, static_cast<int64>(0));

	FRandomStream PassStream(7);
	const bool bPass = FDABarrowChestLogic::EvaluateUnlock(1, 20, PassStream, 15, 45, Coins);
	TestTrue(TEXT("DC 1 with +20 modifier succeeds"), bPass);
	TestTrue(TEXT("Coin reward stays within configured [15, 45] range"), Coins >= 15 && Coins <= 45);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABuriedBellLogicTest, "DA.Gameplay.World.BuriedBellExcavation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDABuriedBellLogicTest::RunTest(const FString& Parameters)
{
	FRandomStream FailStream(2);
	TestFalse(TEXT("DC 30 with -5 modifier fails excavation"),
		FDABuriedBellLogic::EvaluateExcavation(30, -5, FailStream));

	FRandomStream PassStream(9);
	TestTrue(TEXT("DC 1 with +20 modifier succeeds excavation"),
		FDABuriedBellLogic::EvaluateExcavation(1, 20, PassStream));
	return true;
}

#endif
