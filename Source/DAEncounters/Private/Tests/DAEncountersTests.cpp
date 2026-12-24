// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the pure enemy rules: shapes, brain, attack choice, loot rolls, boss phases, contribution and presets.
// Run: UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Encounters;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Boss/DABossDefinition.h"
#include "Enemies/DAEnemyBrain.h"
#include "Enemies/DAEnemyContribution.h"
#include "Enemies/DAEnemyPresets.h"
#include "Enemies/DASpawnTable.h"
#include "UObject/Package.h"

namespace DAEncounterTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAShapeTest, "DA.Encounters.Shape.Contains", DAEncounterTests::Flags)
bool FDAShapeTest::RunTest(const FString& Parameters)
{
	FDAAttackShape Cone;
	Cone.Kind = EDAAttackShapeKind::Cone;
	Cone.Reach = 300.f;
	Cone.ConeAngleDegrees = 90.f;
	const FVector O = FVector::ZeroVector;
	TestTrue(TEXT("In front"), Cone.Contains(O, FVector::ForwardVector, FVector(200, 0, 0)));
	TestFalse(TEXT("Behind"), Cone.Contains(O, FVector::ForwardVector, FVector(-100, 0, 0)));
	TestFalse(TEXT("Too far"), Cone.Contains(O, FVector::ForwardVector, FVector(400, 0, 0)));
	TestFalse(TEXT("Outside the angle"), Cone.Contains(O, FVector::ForwardVector, FVector(100, 200, 0)));

	FDAAttackShape Circle;
	Circle.Kind = EDAAttackShapeKind::Circle;
	Circle.Reach = 300.f;
	TestTrue(TEXT("Circle behind"), Circle.Contains(O, FVector::ForwardVector, FVector(-250, 0, 500)));
	TestFalse(TEXT("Circle outside"), Circle.Contains(O, FVector::ForwardVector, FVector(-350, 0, 0)));

	FDAAttackShape Line;
	Line.Kind = EDAAttackShapeKind::Line;
	Line.Reach = 900.f;
	Line.LineWidth = 200.f;
	TestTrue(TEXT("Line centre"), Line.Contains(O, FVector::ForwardVector, FVector(800, 90, 0)));
	TestFalse(TEXT("Line beside"), Line.Contains(O, FVector::ForwardVector, FVector(800, 150, 0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABrainTest, "DA.Encounters.Brain.AggroLeashGiveUp", DAEncounterTests::Flags)
bool FDABrainTest::RunTest(const FString& Parameters)
{
	FDAAggroRules Rules;
	Rules.AggroRadius = 1000.f;
	Rules.LeashRadius = 2000.f;
	Rules.GiveUpSeconds = 5.f;

	FDAEnemyBrain Brain;
	FDAEnemyBrainInput In;
	In.Home = FVector::ZeroVector;
	In.Self = FVector::ZeroVector;
	In.bHasTarget = true;
	In.Target = FVector(1500, 0, 0);
	TestEqual(TEXT("Out of aggro: stays idle"), Brain.Think(Rules, In).State, EDAEnemyBrainState::Idle);

	In.Target = FVector(800, 0, 0);
	FDAEnemyBrainDecision D = Brain.Think(Rules, In);
	TestEqual(TEXT("Notices"), D.State, EDAEnemyBrainState::Chasing);
	TestTrue(TEXT("Walks at it"), D.bMoveToTarget);

	In.StartableAttack = 0;
	D = Brain.Think(Rules, In);
	TestTrue(TEXT("Starts the attack"), D.bStartAttack);
	Brain.NotifyAttackFinished();
	In.StartableAttack = INDEX_NONE;

	In.Self = FVector(2500, 0, 0);
	D = Brain.Think(Rules, In);
	TestEqual(TEXT("Leashed"), D.State, EDAEnemyBrainState::Returning);
	TestTrue(TEXT("Drops target"), D.bDropTarget);

	In.Self = FVector(50, 0, 0);
	In.bHasTarget = false;
	D = Brain.Think(Rules, In);
	TestTrue(TEXT("Arrived home"), D.bResetCompleted);
	TestEqual(TEXT("Idle again"), D.State, EDAEnemyBrainState::Idle);

	// Give up: target stays out of aggro range and nobody hurts it.
	FDAEnemyBrain Second;
	In = FDAEnemyBrainInput();
	In.bHasTarget = true;
	In.Target = FVector(900, 0, 0);
	Second.Think(Rules, In);
	In.Now = 10.0;
	In.Target = FVector(1800, 0, 0);
	TestEqual(TEXT("Gave up"), Second.Think(Rules, In).State, EDAEnemyBrainState::Returning);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABrainRangedTest, "DA.Encounters.Brain.ShotFromRangeAndLeashReset", DAEncounterTests::Flags)
bool FDABrainRangedTest::RunTest(const FString& Parameters)
{
	FDAAggroRules Rules;
	Rules.AggroRadius = 1000.f;
	Rules.LeashRadius = 2000.f;
	Rules.GiveUpSeconds = 5.f;

	// An archer far outside aggro range: ignored until the arrow lands, then chased.
	FDAEnemyBrain Brain;
	FDAEnemyBrainInput In;
	In.bHasTarget = true;
	In.Target = FVector(4000, 0, 0);
	In.Now = 1.0;
	TestEqual(TEXT("Unhurt and out of range: stays idle"), Brain.Think(Rules, In).State, EDAEnemyBrainState::Idle);
	In.Now = 2.0;
	In.LastHurtTime = 1.9;
	FDAEnemyBrainDecision D = Brain.Think(Rules, In);
	TestEqual(TEXT("Hurt from range: chases"), D.State, EDAEnemyBrainState::Chasing);
	TestTrue(TEXT("Walks at the archer"), D.bMoveToTarget);

	// An old hit doesn't wake a fresh idle enemy.
	FDAEnemyBrain Calm;
	In.Now = 30.0;
	In.LastHurtTime = 2.0;
	TestEqual(TEXT("Long-ago hit: stays idle"), Calm.Think(Rules, In).State, EDAEnemyBrainState::Idle);

	// Leashed, then shot on the walk home: resets on the spot instead of dying for free, and keeps walking home.
	In.Now = 40.0;
	In.Self = FVector(2500, 0, 0);
	In.Target = FVector(3000, 0, 0);
	In.LastHurtTime = 39.9;
	D = Brain.Think(Rules, In);
	TestEqual(TEXT("Leashed"), D.State, EDAEnemyBrainState::Returning);
	In.Now = 41.0;
	In.Self = FVector(2300, 0, 0);
	D = Brain.Think(Rules, In);
	TestFalse(TEXT("Not hit since the leash: no reset yet"), D.bResetCompleted);
	TestTrue(TEXT("Walking home"), D.bMoveHome);
	In.Now = 42.0;
	In.LastHurtTime = 41.5;
	D = Brain.Think(Rules, In);
	TestTrue(TEXT("Hit on the way home: resets (heals)"), D.bResetCompleted);
	TestEqual(TEXT("Still returning"), D.State, EDAEnemyBrainState::Returning);
	In.Now = 42.2;
	D = Brain.Think(Rules, In);
	TestFalse(TEXT("The same hit doesn't reset it twice"), D.bResetCompleted);
	TestTrue(TEXT("Keeps walking home"), D.bMoveHome);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASelectorTest, "DA.Encounters.Attacks.Selector", DAEncounterTests::Flags)
bool FDASelectorTest::RunTest(const FString& Parameters)
{
	TArray<FDAEnemyAttack> Attacks;
	Attacks.AddDefaulted(2);
	Attacks[0].MaxTargetDistance = 200.f;
	Attacks[1].MinTargetDistance = 300.f;
	Attacks[1].MaxTargetDistance = 600.f;
	TArray<double> Ready = { 0.0, 0.0 };
	TestEqual(TEXT("Close: attack 0"), FDAEnemyAttackSelector::Pick(Attacks, {}, Ready, 1.0, 100.0, INDEX_NONE, 0), 0);
	TestEqual(TEXT("Far: attack 1"), FDAEnemyAttackSelector::Pick(Attacks, {}, Ready, 1.0, 400.0, INDEX_NONE, 0), 1);
	TestEqual(TEXT("Between: none"), FDAEnemyAttackSelector::Pick(Attacks, {}, Ready, 1.0, 250.0, INDEX_NONE, 0), (int32)INDEX_NONE);
	Ready[0] = 5.0;
	TestEqual(TEXT("On cooldown"), FDAEnemyAttackSelector::Pick(Attacks, {}, Ready, 1.0, 100.0, INDEX_NONE, 0), (int32)INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDALootRollTest, "DA.Encounters.Loot.SeededRoll", DAEncounterTests::Flags)
bool FDALootRollTest::RunTest(const FString& Parameters)
{
	FDALootTable Table;
	FDALootEntry Entry;
	Entry.Item = FDAItemAmount(TEXT("Item_Test"), 2);
	Entry.MaxCount = 5;
	Entry.ChanceBasisPoints = 10000;
	Table.Entries.Add(Entry);
	Table.MinCoins = 10;
	Table.MaxCoins = 20;
	const FDALootRollResult A = FDALootRoll::Roll(Table, 99);
	const FDALootRollResult B = FDALootRoll::Roll(Table, 99);
	TestEqual(TEXT("Same seed, same coin"), A.Coins, B.Coins);
	TestTrue(TEXT("Coin in range"), A.Coins >= 10 && A.Coins <= 20);
	TestEqual(TEXT("Always drops"), A.Items.Num(), 1);
	TestTrue(TEXT("Count in range"), A.Items[0].Count >= 2 && A.Items[0].Count <= 5);
	Table.Entries[0].ChanceBasisPoints = 0;
	TestEqual(TEXT("Never drops"), FDALootRoll::Roll(Table, 99).Items.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAContributionTest, "DA.Encounters.Contribution.Split", DAEncounterTests::Flags)
bool FDAContributionTest::RunTest(const FString& Parameters)
{
	FDAEnemyContribution C;
	C.AddDamage(7, 90.f);
	C.AddDamage(3, 8.f);
	C.AddDamage(5, 2.f);
	TestEqual(TEXT("Participants at 5%"), C.GetParticipants(0.05f), TArray<int32>({ 3, 7 }));
	int64 Sum = 0;
	for (int32 I = 0; I < 3; ++I)
	{
		Sum += FDAEnemyContribution::SplitCoins(10, 3, I);
	}
	TestEqual(TEXT("Split loses nothing"), Sum, (int64)10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABossPhaseTest, "DA.Encounters.Boss.Phases", DAEncounterTests::Flags)
bool FDABossPhaseTest::RunTest(const FString& Parameters)
{
	const UDABossDefinition* Boss = Cast<UDABossDefinition>(DAEnemyPresets::FindPreset(TEXT("Boss_Warlord")));
	if (!TestNotNull(TEXT("Warlord preset"), Boss))
	{
		return false;
	}
	TestEqual(TEXT("Full health"), FDABossPhaseRules::PhaseForHealth(Boss->Phases, 1.f), 0);
	TestEqual(TEXT("Half"), FDABossPhaseRules::PhaseForHealth(Boss->Phases, 0.5f), 1);
	TestEqual(TEXT("Low"), FDABossPhaseRules::PhaseForHealth(Boss->Phases, 0.1f), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPresetsTest, "DA.Encounters.Presets.AllValidAndDodgeable", DAEncounterTests::Flags)
bool FDAPresetsTest::RunTest(const FString& Parameters)
{
	for (const FName Id : DAEnemyPresets::GetAllIds())
	{
		const UDAEnemyDefinition* Def = DAEnemyPresets::FindPreset(Id);
		if (!TestNotNull(*Id.ToString(), Def))
		{
			continue;
		}
		TestEqual(*FString::Printf(TEXT("%s validates"), *Id.ToString()), Def->Validate(), FString());
		for (const FDAEnemyAttack& Attack : Def->Attacks)
		{
			TestTrue(*FString::Printf(TEXT("%s/%s windup is dodgeable"), *Id.ToString(), *Attack.Name.ToString()),
				Attack.WindupSeconds >= FDAEnemyAttack::MinWindupSeconds);
		}
	}
	TArray<FDASpawnSlot> A, B;
	UDASpawnTable* Table = DAEnemyPresets::CreateWildsTable(GetTransientPackage());
	FDASpawnPlanner::Plan(Table->Entries, 3000.f, 400.f, 5, A);
	FDASpawnPlanner::Plan(Table->Entries, 3000.f, 400.f, 5, B);
	TestEqual(TEXT("Same seed, same count"), A.Num(), B.Num());
	TestTrue(TEXT("Spawns something"), A.Num() > 0);
	return true;
}

#endif
