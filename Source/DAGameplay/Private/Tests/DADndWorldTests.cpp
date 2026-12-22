// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dice/DADndWorldInteractions.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace DADndWorldTestsPrivate
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADndLockpickTest, "DA.Gameplay.DndWorld.Lockpick", DADndWorldTestsPrivate::TestFlags)
bool FDADndLockpickTest::RunTest(const FString& Parameters)
{
	FRandomStream Stream(42);
	bool bSawSuccess = false;
	bool bSawCritSuccess = false;
	bool bSawCritFail = false;

	for (int32 i = 0; i < 300; ++i)
	{
		const FDALockpickResult R = FDADndWorldLogic::TryPickLock(4, 12, EDADiceRollMode::Normal, &Stream);
		if (R.Roll.bCriticalSuccess)
		{
			bSawCritSuccess = true;
			TestTrue(TEXT("Crit opens lock"), R.bOpened);
			TestFalse(TEXT("Crit preserves pick"), R.bConsumedPick);
		}
		if (R.Roll.bCriticalFailure)
		{
			bSawCritFail = true;
			TestFalse(TEXT("Crit fail does not open"), R.bOpened);
			TestTrue(TEXT("Crit fail breaks pick"), R.bBrokenPick);
		}
		if (R.bOpened)
		{
			bSawSuccess = true;
		}
	}

	TestTrue(TEXT("Saw lockpick success"), bSawSuccess);
	TestTrue(TEXT("Saw nat 20"), bSawCritSuccess);
	TestTrue(TEXT("Saw nat 1"), bSawCritFail);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADndSkillModifierTest, "DA.Gameplay.DndWorld.SkillModifier", DADndWorldTestsPrivate::TestFlags)
bool FDADndSkillModifierTest::RunTest(const FString& Parameters)
{
	FDAWorldDiceRules Rules;
	Rules.SkillLevelsPerPoint = 10.f;
	Rules.MaxSkillBonus = 12;
	TestEqual(TEXT("Untrained adds nothing"), Rules.ModifierForLevel(1), 0);
	TestEqual(TEXT("Level 35 adds 3"), Rules.ModifierForLevel(35), 3);
	TestEqual(TEXT("Uncapped skill still stops at the most a roll allows"), Rules.ModifierForLevel(900), 12);
	TestEqual(TEXT("A nonsense level adds nothing"), Rules.ModifierForLevel(-5), 0);
	TestEqual(TEXT("DC 14 is fair for level 30"), Rules.ChallengeForDC(14), 30.f);
	TestEqual(TEXT("An easy check is a beginner's"), Rules.ChallengeForDC(5), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADndHaggleAntiExploitTest, "DA.Gameplay.DndWorld.HaggleBounds", DADndWorldTestsPrivate::TestFlags)
bool FDADndHaggleAntiExploitTest::RunTest(const FString& Parameters)
{
	FRandomStream Stream(1337);
	const int64 BuyBase = 100;
	const int64 MerchantBuyBackFloor = 92;

	for (int32 i = 0; i < 100; ++i)
	{
		const FDAHaggleResult Buy = FDADndWorldLogic::TryHagglePrice(BuyBase, MerchantBuyBackFloor, true, 10, 10, EDADiceRollMode::Advantage, &Stream);
		TestTrue(TEXT("Haggled buy never drops below merchant floor"), Buy.AdjustedPrice >= MerchantBuyBackFloor);
		TestTrue(TEXT("Haggled buy never exceeds base"), Buy.AdjustedPrice <= BuyBase);

		const FDAHaggleResult Sell = FDADndWorldLogic::TryHagglePrice(50, 54, false, 10, 10, EDADiceRollMode::Advantage, &Stream);
		TestTrue(TEXT("Haggled sell never exceeds ceiling"), Sell.AdjustedPrice <= 54);
		TestTrue(TEXT("Haggled sell never drops below base"), Sell.AdjustedPrice >= 50);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADndHagglePriceTest, "DA.Gameplay.DndWorld.HagglePrice", DADndWorldTestsPrivate::TestFlags)
bool FDADndHagglePriceTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("8% off 100"), FDADndWorldLogic::HagglePrice(100, 80, true, 8), int64(92));
	TestEqual(TEXT("At least one coin off cheap goods"), FDADndWorldLogic::HagglePrice(7, 6, true, 8), int64(6));
	TestEqual(TEXT("Never below the bound"), FDADndWorldLogic::HagglePrice(100, 95, true, 15), int64(95));
	TestEqual(TEXT("A bound above the price does not raise it"), FDADndWorldLogic::HagglePrice(90, 100, true, 15), int64(90));
	TestEqual(TEXT("6% on top of 50"), FDADndWorldLogic::HagglePrice(50, 80, false, 6), int64(53));
	TestEqual(TEXT("Never above the bound"), FDADndWorldLogic::HagglePrice(50, 51, false, 12), int64(51));
	TestEqual(TEXT("A bound below the offer does not cut it"), FDADndWorldLogic::HagglePrice(50, 40, false, 12), int64(50));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADndTavernDiceConservationTest, "DA.Gameplay.DndWorld.TavernDiceConservation", DADndWorldTestsPrivate::TestFlags)
bool FDADndTavernDiceConservationTest::RunTest(const FString& Parameters)
{
	FDACoinPurse Player(500);
	FDACoinPurse House(500);
	const int64 InitialTotal = Player.GetCoins() + House.GetCoins();

	// Invalid wagers must be refused without touching purses.
	TestFalse(TEXT("Zero wager refused"), FDADndWorldLogic::PlayTavernDiceRound(Player, House, 0).bValid);
	TestFalse(TEXT("Over-cap wager refused"), FDADndWorldLogic::PlayTavernDiceRound(Player, House, 999, 500).bValid);
	TestFalse(TEXT("Unaffordable wager refused"), FDADndWorldLogic::PlayTavernDiceRound(Player, House, 600, 1000).bValid);

	FRandomStream Stream(777);
	int32 ValidRounds = 0;
	for (int32 i = 0; i < 500; ++i)
	{
		const FDATavernDiceResult Round = FDADndWorldLogic::PlayTavernDiceRound(Player, House, 10, 500, &Stream);
		if (Round.bValid)
		{
			++ValidRounds;
			TestTrue(TEXT("2d6 in 2..12"), Round.PlayerRoll >= 2 && Round.PlayerRoll <= 12 && Round.OpponentRoll >= 2 && Round.OpponentRoll <= 12);
		}
		TestEqual(TEXT("Total coin strictly conserved"), Player.GetCoins() + House.GetCoins(), InitialTotal);
	}
	TestTrue(TEXT("Played many valid rounds"), ValidRounds > 0);
	return true;
}

#endif
