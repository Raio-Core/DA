// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#if WITH_DEV_AUTOMATION_TESTS

#include "Hire/DAHireRules.h"
#include "Misc/AutomationTest.h"
#include "Tests/DALivelihoodTestCatalog.h"

namespace
{
	FDANpcMemory MakeMemory(EDAFactKind Kind, const FDAPersonRef& Actor, float Confidence)
	{
		FDANpcMemory Memory;
		Memory.Fact.FactId = 1;
		Memory.Fact.Kind = Kind;
		Memory.Fact.Actor = Actor;
		Memory.Confidence = Confidence;
		return Memory;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAHireWageTest, "DA.Livelihoods.Hire.AskingWage", DALivelihoodTests::Flags)

bool FDAHireWageTest::RunTest(const FString& Parameters)
{
	const FDAHireRules Rules = FDAHireRules::MakeDefault();
	const FDAHireRoleTerms* Labourer = Rules.FindRole(TEXT("Labourer"));
	const FDAHireRoleTerms* Smith = Rules.FindRole(TEXT("Smith"));
	if (!TestNotNull(TEXT("Labourer terms"), Labourer) || !TestNotNull(TEXT("Smith terms"), Smith))
	{
		return false;
	}
	TestEqual(TEXT("A broke labourer asks the base wage"), FDAHireLogic::AskingDailyWage(Rules, *Labourer, 0, false), static_cast<int64>(8));
	TestTrue(TEXT("A smith costs more than a labourer"), FDAHireLogic::AskingDailyWage(Rules, *Smith, 0, false) > FDAHireLogic::AskingDailyWage(Rules, *Labourer, 0, false));
	TestEqual(TEXT("Wealth raises the wage: 400 coin = +20%"), FDAHireLogic::AskingDailyWage(Rules, *Smith, 400, false), static_cast<int64>(24));
	TestEqual(TEXT("The wealth premium is capped"), FDAHireLogic::AskingDailyWage(Rules, *Smith, 1000000, false), static_cast<int64>(40));
	TestEqual(TEXT("Past kindness earns a discount"), FDAHireLogic::AskingDailyWage(Rules, *Smith, 0, true), static_cast<int64>(18));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAHireJudgeTest, "DA.Livelihoods.Hire.Judge", DALivelihoodTests::Flags)

bool FDAHireJudgeTest::RunTest(const FString& Parameters)
{
	const FDAHireRules Rules = FDAHireRules::MakeDefault();
	const FDAPersonRef Player = FDAPersonRef::FromPlayer(7);
	const FDAPersonRef Other = FDAPersonRef::FromPlayer(9);
	FDANpcRecord Npc;

	TestTrue(TEXT("A labourer labours"), FDAHireLogic::Judge(Rules, Npc, TEXT("Labourer"), EDAHireTask::Labour, Player) == EDAHireResult::Ok);
	TestTrue(TEXT("A labourer does not guard"), FDAHireLogic::Judge(Rules, Npc, TEXT("Labourer"), EDAHireTask::Guard, Player) == EDAHireResult::NotForHire);
	TestTrue(TEXT("A soldier guards"), FDAHireLogic::Judge(Rules, Npc, TEXT("Soldier"), EDAHireTask::Guard, Player) == EDAHireResult::Ok);
	TestTrue(TEXT("Someone with no calling is not for hire"), FDAHireLogic::Judge(Rules, Npc, NAME_None, EDAHireTask::Labour, Player) == EDAHireResult::NotForHire);

	Npc.Memories.Add(MakeMemory(EDAFactKind::Robbed, Player, 0.9f));
	TestTrue(TEXT("They will not work for someone they saw rob"), FDAHireLogic::Judge(Rules, Npc, TEXT("Labourer"), EDAHireTask::Labour, Player) == EDAHireResult::Refused);
	TestTrue(TEXT("The grudge is against that player only"), FDAHireLogic::Judge(Rules, Npc, TEXT("Labourer"), EDAHireTask::Labour, Other) == EDAHireResult::Ok);

	FDANpcRecord Doubter;
	Doubter.Memories.Add(MakeMemory(EDAFactKind::Killed, Player, 0.1f));
	TestTrue(TEXT("A faint rumour is not a grudge"), FDAHireLogic::Judge(Rules, Doubter, TEXT("Labourer"), EDAHireTask::Labour, Player) == EDAHireResult::Ok);

	FDANpcRecord Friend;
	Friend.Memories.Add(MakeMemory(EDAFactKind::Helped, Player, 1.f));
	TestTrue(TEXT("Kindness is remembered"), FDAHireLogic::WasHelpedBy(Friend, Player));
	TestFalse(TEXT("Kindness is not a grudge"), FDAHireLogic::HoldsGrudge(Friend, Player, Rules.GrudgeMinConfidence));

	FDANpcRecord Dead;
	Dead.bAlive = false;
	TestTrue(TEXT("The dead do not work"), FDAHireLogic::Judge(Rules, Dead, TEXT("Labourer"), EDAHireTask::Labour, Player) == EDAHireResult::NotAlive);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAHireLabourTest, "DA.Livelihoods.Hire.Labour", DALivelihoodTests::Flags)

bool FDAHireLabourTest::RunTest(const FString& Parameters)
{
	const FDAHireRules Rules = FDAHireRules::MakeDefault();
	const FDAHireRoleTerms& Terms = *Rules.FindRole(TEXT("Labourer"));
	constexpr double Day = FDAHireLogic::SimSecondsPerDay;

	FDAHireContract Contract;
	Contract.ContractId = 1;
	Contract.Task = EDAHireTask::Labour;
	Contract.StartSimTime = 1000.0;
	Contract.LabourAccountedSimTime = 1000.0;
	Contract.EndSimTime = 1000.0 + 10 * Day;

	TestEqual(TEXT("Half a day yields nothing yet"), FDAHireLogic::AccrueLabour(Contract, Terms, 1000.0 + 0.5 * Day, 3), 0);
	TestEqual(TEXT("A whole day yields a day's labour"), FDAHireLogic::AccrueLabour(Contract, Terms, 1000.0 + 1.2 * Day, 3), 1);
	TestEqual(TEXT("5 logs + 5 stone"), Contract.CountOwed(), 10);
	TestEqual(TEXT("Five more days fill the pile at three days"), FDAHireLogic::AccrueLabour(Contract, Terms, 1000.0 + 6.5 * Day, 3), 2);
	TestEqual(TEXT("Pile is capped"), Contract.CountOwed(), 30);
	Contract.Owed.Reset();
	TestEqual(TEXT("Idle days are not paid back after collecting"), FDAHireLogic::AccrueLabour(Contract, Terms, 1000.0 + 6.9 * Day, 3), 0);
	TestEqual(TEXT("Work stops when the contract ends"), FDAHireLogic::AccrueLabour(Contract, Terms, 1000.0 + 50 * Day, 3), 3);

	FDAHireContract Guard = Contract;
	Guard.Task = EDAHireTask::Guard;
	Guard.Owed.Reset();
	Guard.LabourAccountedSimTime = 1000.0;
	TestEqual(TEXT("Guards do not fell trees"), FDAHireLogic::AccrueLabour(Guard, Terms, 1000.0 + 5 * Day, 3), 0);
	return true;
}

#endif
