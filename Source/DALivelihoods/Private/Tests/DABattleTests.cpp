// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#if WITH_DEV_AUTOMATION_TESTS

#include "Battles/DABattleTypes.h"
#include "Misc/AutomationTest.h"
#include "Tests/DALivelihoodTestCatalog.h"

namespace
{
	const FName Crown(TEXT("Faction_EmberCrown"));
	const FName Steppe(TEXT("Faction_SteppeHosts"));
	const FName Cloister(TEXT("Faction_GreyCloister"));
	const FName Region(TEXT("Region_Test"));
	const FName P7(TEXT("Steam_7"));
	const FName P9(TEXT("Steam_9"));

	/** The war map as Config/DefaultGame.ini ships it, plus a pair naming the mercenaries, which must be ignored. */
	FDABattleRules MakeRules()
	{
		FDABattleRules Rules = MakeRules();
		Rules.Wars = {
			FDAFactionWar(Crown, Steppe),
			FDAFactionWar(Crown, TEXT("Faction_Wyrdkin")),
			FDAFactionWar(Cloister, TEXT("Faction_Wyrdkin")),
			FDAFactionWar(TEXT("Faction_FreeCompanies"), Crown),
		};
		return Rules;
	}

	FDABattle MakeBattle(int32 Attackers, int32 Defenders)
	{
		FDABattle Battle;
		Battle.BattleId = 1;
		Battle.Region = Region;
		Battle.Sides.SetNum(2);
		Battle.Sides[0].FactionId = Steppe;
		Battle.Sides[1].FactionId = Crown;
		int64 Next = 1;
		for (int32 N = 0; N < Attackers; ++N)
		{
			Battle.Sides[0].Fighters.Add(FDANpcId(Next++));
		}
		for (int32 N = 0; N < Defenders; ++N)
		{
			Battle.Sides[1].Fighters.Add(FDANpcId(Next++));
		}
		return Battle;
	}

	/** Fights to the end; returns the winner. */
	int32 FightOut(FDABattle& Battle, const FDABattleRules& Rules, int32 Seed, TArray<FDANpcId>& Dead)
	{
		FRandomStream Random(Seed);
		FDABattleLogic::BeginFighting(Battle, Rules);
		while (Battle.Winner < 0)
		{
			FDABattleLogic::ResolveRound(Battle, Rules, Random, TSet<FDANpcId>(), Dead);
			Battle.Winner = FDABattleLogic::CheckWinner(Battle, Rules);
		}
		return Battle.Winner;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABattleWarsTest, "DA.Livelihoods.Battles.Wars", DALivelihoodTests::Flags)

bool FDABattleWarsTest::RunTest(const FString& Parameters)
{
	const FDABattleRules Rules = MakeRules();
	TestTrue(TEXT("Crown and Steppe are at war"), Rules.AreAtWar(Crown, Steppe));
	TestTrue(TEXT("War goes both ways"), Rules.AreAtWar(Steppe, Crown));
	TestFalse(TEXT("Crown and Cloister are not"), Rules.AreAtWar(Crown, Cloister));
	TestFalse(TEXT("Nobody is at war with themselves"), Rules.AreAtWar(Crown, Crown));
	TestFalse(TEXT("Free Companies stay neutral even if a war is configured for them"), Rules.AreAtWar(TEXT("Faction_FreeCompanies"), Crown));
	TestFalse(TEXT("The code default declares no wars: the war map is data"), FDABattleRules::MakeDefault().AreAtWar(Crown, Steppe));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABattleDiceTest, "DA.Livelihoods.Battles.Dice", DALivelihoodTests::Flags)

bool FDABattleDiceTest::RunTest(const FString& Parameters)
{
	const FDABattleRules Rules = MakeRules();

	FDABattle A = MakeBattle(6, 6);
	FDABattle B = MakeBattle(6, 6);
	TArray<FDANpcId> DeadA, DeadB;
	FightOut(A, Rules, 77, DeadA);
	FightOut(B, Rules, 77, DeadB);
	TestTrue(TEXT("Same seed, same battle"), DeadA == DeadB && A.Winner == B.Winner && A.Round == B.Round);
	TestTrue(TEXT("Soldiers die in battle"), DeadA.Num() > 0);
	TestEqual(TEXT("Losses match the dead"), A.Sides[0].Losses + A.Sides[1].Losses, DeadA.Num());
	TestTrue(TEXT("It ends"), A.Round <= Rules.MaxRounds);

	int32 BigWins = 0;
	for (int32 Seed = 1; Seed <= 40; ++Seed)
	{
		FDABattle Lopsided = MakeBattle(12, 4);
		TArray<FDANpcId> Dead;
		BigWins += FightOut(Lopsided, Rules, Seed, Dead) == 0 ? 1 : 0;
	}
	TestTrue(TEXT("Twelve beat four nearly always"), BigWins >= 36);

	int32 HelpedWins = 0;
	for (int32 Seed = 1; Seed <= 40; ++Seed)
	{
		FDABattle Even = MakeBattle(6, 6);
		Even.Sides[1].Players.Add(P7);
		Even.Sides[1].PlayersPresent = 1;
		TArray<FDANpcId> Dead;
		HelpedWins += FightOut(Even, Rules, Seed, Dead) == 1 ? 1 : 0;
	}
	TestTrue(TEXT("A player tips an even fight"), HelpedWins >= 26);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABattleProtectedTest, "DA.Livelihoods.Battles.BodiesDieByHand", DALivelihoodTests::Flags)

bool FDABattleProtectedTest::RunTest(const FString& Parameters)
{
	FDABattleRules Rules = MakeRules();
	Rules.LethalityPerRound = 0.2f;
	FDABattle Battle = MakeBattle(5, 5);
	TSet<FDANpcId> Bodies = {FDANpcId(1), FDANpcId(2)};
	FRandomStream Random(3);
	FDABattleLogic::BeginFighting(Battle, Rules);
	TArray<FDANpcId> Dead;
	FDABattleLogic::ResolveRound(Battle, Rules, Random, Bodies, Dead);
	TestTrue(TEXT("Someone fell"), Dead.Num() > 0);
	TestFalse(TEXT("Soldiers with a body on the field are not taken by the dice while others stand"), Dead.Contains(FDANpcId(1)) || Dead.Contains(FDANpcId(2)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABattleJoinTest, "DA.Livelihoods.Battles.Join", DALivelihoodTests::Flags)

bool FDABattleJoinTest::RunTest(const FString& Parameters)
{
	const FDABattleRules Rules = MakeRules();
	FDABattle Battle = MakeBattle(4, 4);
	TestTrue(TEXT("Anyone may join a side"), FDABattleLogic::CanJoin(Battle, 1, P7, 0.f, Rules) == EDABattleJoinResult::Ok);
	Battle.Sides[1].Players.Add(P7);
	TestEqual(TEXT("Player 7 fights for the defenders"), FDABattleLogic::SideOfPlayer(Battle, P7), 1);
	TestTrue(TEXT("Cannot switch sides"), FDABattleLogic::CanJoin(Battle, 0, P7, 0.f, Rules) == EDABattleJoinResult::OtherSide);
	TestTrue(TEXT("A distrusted player is turned away"), FDABattleLogic::CanJoin(Battle, 0, P9, -50.f, Rules) == EDABattleJoinResult::Distrusted);
	Battle.Phase = EDABattlePhase::Over;
	TestTrue(TEXT("Too late"), FDABattleLogic::CanJoin(Battle, 0, P9, 0.f, Rules) == EDABattleJoinResult::BattleOver);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABattleOutcomeTest, "DA.Livelihoods.Battles.StandingAndPressure", DALivelihoodTests::Flags)

bool FDABattleOutcomeTest::RunTest(const FString& Parameters)
{
	const FDABattleRules Rules = MakeRules();
	FDAFactionLedger Ledger;
	Ledger.AddInfluence(Region, Crown, 50.f);
	TestTrue(TEXT("Crown holds the region"), Ledger.GetDominantFaction(Region) == Crown);
	TestEqual(TEXT("No pressure yet"), Ledger.GetPressure(Region, Crown, Rules), 0.f);

	FDABattle Battle = MakeBattle(6, 6);
	Battle.Sides[0].Players.Add(P9); // fought for the Steppe
	Battle.Sides[1].Players.Add(P7); // fought for the Crown
	Battle.Winner = 0;
	FDABattleLogic::ApplyOutcome(Battle, Rules, Ledger);

	TestEqual(TEXT("Winner gains standing with their side"), Ledger.GetStanding(P9, Steppe), Rules.StandingForWin);
	TestEqual(TEXT("Winner is hated by the losers"), Ledger.GetStanding(P9, Crown), -Rules.StandingLostWithEnemy);
	TestEqual(TEXT("Loser still earns respect"), Ledger.GetStanding(P7, Crown), Rules.StandingForLoss);
	TestEqual(TEXT("Steppe now presses on the region"), Ledger.GetPressure(Region, Crown, Rules), Rules.InfluenceForWin);
	TestEqual(TEXT("Crown lost ground"), Ledger.GetInfluence(Region, Crown), 50.f - Rules.InfluenceLostByLoser);

	for (int32 N = 0; N < 20; ++N)
	{
		Ledger.AddStanding(P9, Steppe, 10.f);
		Ledger.AddInfluence(Region, Steppe, 10.f);
	}
	TestEqual(TEXT("Standing caps at 100"), Ledger.GetStanding(P9, Steppe), 100.f);
	TestEqual(TEXT("Influence caps at 100"), Ledger.GetInfluence(Region, Steppe), 100.f);
	TestTrue(TEXT("Steppe now holds the region"), Ledger.GetDominantFaction(Region) == Steppe);
	return true;
}

#endif
