// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for life inside as contests of many factors: breaking out (four ways, against walls, guards and the
// prisoner's record), gambling (skill, sleight, loaded dice and nerve against the table, never a coin faucet) and
// how much an hour of work is worth (skill, fatigue, health, the guards' view, contacts). Fixed rolls, so every
// result is repeatable. Plain data: no world, actor or network.
// Run: Automation RunTests DA.Gameplay.Prison
//
// Everything is qualified with DAPrisonLifeTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Infamy/DABountyPayouts.h"
#include "Infamy/DAInfamyLedger.h"
#include "Infamy/DAInfamyTypes.h"
#include "Infamy/DAJusticeTypes.h"
#include "Infamy/DAPrisonLife.h"
#include "Persistence/DAInfamyPersistence.h"

#include <limits>

namespace DAPrisonLifeTests
{
	constexpr EAutomationTestFlags PrisonFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName PrisonLand(TEXT("Faction_EmberCrown"));

	/** A middling try at the cell lock in jail, at dusk, with a guard about. */
	FDAEscapeContext Middling(EDAEscapeMethod Method = EDAEscapeMethod::Locks)
	{
		FDAEscapeContext C;
		C.Method = Method;
		C.PrimaryLevel = 50;
		C.SecondaryLevel = 20;
		C.Light = 0.5f;
		C.GuardsNearby = 1;
		C.PrisonersNearby = 2;
		C.SecondsServed = 600.f;
		return C;
	}

	float Out(const FDAEscapeContext& C, const FDAEscapeRules& R = FDAEscapeRules())
	{
		return FDAPrisonLife::JudgeEscape(C, R).EscapeChance;
	}

	FDAWagerContext Table()
	{
		FDAWagerContext C;
		C.Stake = 10;
		C.Purse = 200;
		C.GamblingLevel = 40;
		C.PickpocketLevel = 20;
		return C;
	}

	/** A player serving prison time for murder in PrisonLand. */
	FDAInfamyLedger LockedUp(const FDAPlayerKey& Player, const FDAInfamyRules& Rules)
	{
		FDAInfamyLedger Ledger;
		FDACrimeReport Report;
		Report.Offender = Player;
		Report.Kind = EDACrimeKind::Murder;
		Report.Magnitude = 3.f;
		Report.Law.Jurisdiction = PrisonLand;
		Report.Witnessing = EDAKillWitnessing::Witnessed;
		const FDAPvPSeasonModifiers NoSeason;
		Ledger.ResolveCrime(Report, Rules, NoSeason, [](const FDAPlayerKey&, const FDAPlayerKey&) { return false; });
		float Seconds = 0.f;
		Ledger.StartSentence(Player, PrisonLand, EDASentenceKind::Prison, Rules, Seconds);
		return Ledger;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPrisonEscapeOddsTest, "DA.Gameplay.Prison.Escape.ManyThingsDecideAWayOut", DAPrisonLifeTests::PrisonFlags)
bool FDAPrisonEscapeOddsTest::RunTest(const FString& Parameters)
{
	const FDAEscapeContext Base = DAPrisonLifeTests::Middling();
	const float BaseOut = DAPrisonLifeTests::Out(Base);
	auto Better = [this, BaseOut](const TCHAR* What, const FDAEscapeContext& C) { TestTrue(What, DAPrisonLifeTests::Out(C) > BaseOut); };
	auto Worse = [this, BaseOut](const TCHAR* What, const FDAEscapeContext& C) { TestTrue(What, DAPrisonLifeTests::Out(C) < BaseOut); };

	FDAEscapeContext C = Base; C.PrimaryLevel = 90; Better(TEXT("A better lockpick"), C);
	C = Base; C.SecondaryLevel = 90; Better(TEXT("Quick fingers help at the lock too"), C);
	C = Base; C.bHasTool = true; Better(TEXT("A bone pick"), C);
	C = Base; C.SecondsServed = 5000.f; Better(TEXT("Knowing the routine"), C);
	C = Base; C.UnderworldStanding = 15.f; Better(TEXT("Friends inside"), C);
	C = Base; C.Light = 0.f; Better(TEXT("Darkness"), C);
	C = Base; C.WeatherCover = 1.f; Better(TEXT("Fog"), C);
	C = Base; C.PrisonersNearby = 10; Better(TEXT("A noisy crowd"), C);
	C = Base; C.bPrison = true; Worse(TEXT("Prison walls are harder than jail"), C);
	C = Base; C.GuardsNearby = 4; Worse(TEXT("More guards"), C);
	C = Base; C.GuardAlertness = 2.f; Worse(TEXT("Guards still alert from the last try"), C);
	C = Base; C.HealthFraction = 0.2f; Worse(TEXT("Badly hurt"), C);
	C = Base; C.CarriedWeight = 60.f; Worse(TEXT("Weighed down"), C);
	C = Base; C.InfamyTier = 3; Worse(TEXT("Infamous prisoners are watched"), C);
	C = Base; C.PastFailedEscapes = 3; Worse(TEXT("The guards know the face"), C);

	// Each way out leans on its own things: darkness on the wall, a crowd on the keys.
	FDAEscapeContext WallLit = DAPrisonLifeTests::Middling(EDAEscapeMethod::Wall);
	FDAEscapeContext WallDark = WallLit; WallDark.Light = 0.f;
	FDAEscapeContext KeysLit = DAPrisonLifeTests::Middling(EDAEscapeMethod::Keys);
	FDAEscapeContext KeysDark = KeysLit; KeysDark.Light = 0.f;
	const FDAEscapeRules Rules;
	TestTrue(TEXT("Darkness matters more for the wall than the keys"),
		FDAPrisonLife::JudgeEscape(WallDark, Rules).Margin - FDAPrisonLife::JudgeEscape(WallLit, Rules).Margin
		> FDAPrisonLife::JudgeEscape(KeysDark, Rules).Margin - FDAPrisonLife::JudgeEscape(KeysLit, Rules).Margin);
	FDAEscapeContext KeysCrowd = KeysLit; KeysCrowd.PrisonersNearby = 12;
	FDAEscapeContext WallCrowd = WallLit; WallCrowd.PrisonersNearby = 12;
	TestTrue(TEXT("A crowd matters more for the keys than the wall"),
		FDAPrisonLife::JudgeEscape(KeysCrowd, Rules).Margin - FDAPrisonLife::JudgeEscape(KeysLit, Rules).Margin
		> FDAPrisonLife::JudgeEscape(WallCrowd, Rules).Margin - FDAPrisonLife::JudgeEscape(WallLit, Rules).Margin);

	// Smooth: every level helps a little, none is a cliff; the chances always add to one.
	float Previous = -1.f;
	float Biggest = 0.f;
	for (int32 Level = 1; Level <= 100; ++Level)
	{
		FDAEscapeContext Step = Base;
		Step.PrimaryLevel = Level;
		const FDAEscapeOdds Odds = FDAPrisonLife::JudgeEscape(Step, Rules);
		TestTrue(TEXT("Chances add to one"), FMath::IsNearlyEqual(Odds.EscapeChance + Odds.CaughtChance + Odds.AbortChance, 1.f, 1e-4f));
		if (Previous >= 0.f)
		{
			TestTrue(TEXT("Never worse with more skill"), Odds.EscapeChance >= Previous);
			Biggest = FMath::Max(Biggest, Odds.EscapeChance - Previous);
		}
		Previous = Odds.EscapeChance;
	}
	TestTrue(TEXT("No level is a cliff"), Biggest < 0.03f);
	TestTrue(TEXT("A harder break is a bigger challenge"),
		FDAPrisonLife::JudgeEscape(FDAEscapeContext(DAPrisonLifeTests::Middling()), Rules).Challenge
		< [&] { FDAEscapeContext Hard = Base; Hard.bPrison = true; Hard.GuardsNearby = 4; return FDAPrisonLife::JudgeEscape(Hard, Rules).Challenge; }());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPrisonEscapeResolveTest, "DA.Gameplay.Prison.Escape.OutCaughtOrBackedOff", DAPrisonLifeTests::PrisonFlags)
bool FDAPrisonEscapeResolveTest::RunTest(const FString& Parameters)
{
	const FDAEscapeRules Rules;
	const FDAEscapeContext Base = DAPrisonLifeTests::Middling();
	const FDAEscapeOdds Odds = FDAPrisonLife::JudgeEscape(Base, Rules);
	TestTrue(TEXT("This try can go any of three ways"), Odds.EscapeChance > 0.f && Odds.AbortChance > 0.f && Odds.CaughtChance > 0.f);

	const FDAEscapeResolution Out = FDAPrisonLife::ResolveEscape(Base, 0.f, Rules);
	TestTrue(TEXT("Lowest roll: out"), Out.Kind == EDAEscapeOutcomeKind::Escaped && Out.StandingEarned > 0.f && Out.LearnWeight == 1.f);
	const FDAEscapeResolution Back = FDAPrisonLife::ResolveEscape(Base, Odds.EscapeChance + Odds.AbortChance * 0.5f, Rules);
	TestTrue(TEXT("Middle roll: backed off, the guards a little warier"), Back.Kind == EDAEscapeOutcomeKind::Aborted
		&& Back.Alertness == Rules.AlertFromAborted && Back.ExtraShare == 0.f);
	const FDAEscapeResolution Caught = FDAPrisonLife::ResolveEscape(Base, 1.f, Rules);
	TestTrue(TEXT("Highest roll: caught, more time"), Caught.Kind == EDAEscapeOutcomeKind::Caught
		&& Caught.ExtraShare >= Rules.MinExtraShare && Caught.ExtraShare <= Rules.MaxExtraShare && !Caught.bAssault);

	// A botch costs more than a near miss, and contraband on you costs more again.
	FDAEscapeContext Botch = Base;
	Botch.PrimaryLevel = 1;
	Botch.bPrison = true;
	Botch.GuardsNearby = 5;
	const float BotchShare = FDAPrisonLife::ResolveEscape(Botch, 1.f, Rules).ExtraShare;
	TestTrue(TEXT("A botch costs more"), BotchShare > Caught.ExtraShare);
	Botch.bCarryingContraband = true;
	TestTrue(TEXT("Caught with a shiv costs more"), FDAPrisonLife::ResolveEscape(Botch, 1.f, Rules).ExtraShare > BotchShare);

	FDAEscapeContext Force = DAPrisonLifeTests::Middling(EDAEscapeMethod::Force);
	TestTrue(TEXT("Caught fighting your way out is assault too"), FDAPrisonLife::ResolveEscape(Force, 1.f, Rules).bAssault);

	// Getting out against long odds makes a bigger name.
	FDAEscapeContext Easy = Base;
	Easy.PrimaryLevel = 100;
	Easy.Light = 0.f;
	Easy.GuardsNearby = 0;
	TestTrue(TEXT("A hard break earns more standing than an easy one"),
		FDAPrisonLife::ResolveEscape(Botch, 0.f, Rules).StandingEarned > FDAPrisonLife::ResolveEscape(Easy, 0.f, Rules).StandingEarned);
	TestTrue(TEXT("A broken roll counts as caught"), FDAPrisonLife::ResolveEscape(Base, std::numeric_limits<float>::quiet_NaN(), Rules).Kind
		== EDAEscapeOutcomeKind::Caught);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPrisonEscapeLedgerTest, "DA.Gameplay.Prison.Escape.TheLedgerKeepsTimeGuardsAndRecord", DAPrisonLifeTests::PrisonFlags)
bool FDAPrisonEscapeLedgerTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R;
	const FDAPlayerKey Lag(FString(TEXT("Lag")));
	FDAInfamyLedger Ledger = DAPrisonLifeTests::LockedUp(Lag, R);
	const FDASentence* Before = Ledger.FindSentence(Lag);
	if (!TestNotNull(TEXT("Locked up"), Before))
	{
		return false;
	}
	const float Original = Before->OriginalSeconds;
	const FDAEscapeOutcome Caught = Ledger.AttemptEscape(Lag, DAPrisonLifeTests::Middling(), 1.f, R);
	TestTrue(TEXT("Caught"), Caught.Result == EDAEscapeResult::Caught && Caught.SecondsAdded > 0.f);
	const FDASentence* After = Ledger.FindSentence(Lag);
	TestTrue(TEXT("Time added"), After && FMath::IsNearlyEqual(After->OriginalSeconds, Original + Caught.SecondsAdded, 0.01f));
	TestTrue(TEXT("The guards are alert"), After && FMath::IsNearlyEqual(After->GuardAlertness, R.Justice.Escape.AlertFromCaught, 1e-4f));
	TestEqual(TEXT("A failed break on the record"), Ledger.FindHistory(Lag)->FailedEscapes, 1);

	// The ledger brings the record and the guards into the next try.
	FDAEscapeContext Next = DAPrisonLifeTests::Middling();
	Ledger.FillEscapeContext(Lag, Next);
	TestTrue(TEXT("The ledger knows it is prison"), Next.bPrison);
	TestTrue(TEXT("...and the alert guards and the failed try"), Next.GuardAlertness > 0.f && Next.PastFailedEscapes == 1);
	TestTrue(TEXT("Straight away is a worse try"), FDAPrisonLife::JudgeEscape(Next, R.Justice.Escape).EscapeChance
		< FDAPrisonLife::JudgeEscape([&] { FDAEscapeContext Calm = Next; Calm.GuardAlertness = 0.f; return Calm; }(), R.Justice.Escape).EscapeChance);

	// Alertness fades with online time served.
	Ledger.ServeSentence(Lag, R.Justice.Escape.AlertnessHalfLifeSeconds, true, R);
	TestTrue(TEXT("Half as alert after a half-life"), FMath::IsNearlyEqual(Ledger.FindSentence(Lag)->GuardAlertness,
		R.Justice.Escape.AlertFromCaught * 0.5f, 1e-3f));

	// Backing off leaves the sentence as it was but the guards warier.
	const float LeftBefore = Ledger.FindSentence(Lag)->SecondsLeft;
	FDAEscapeContext Mid = DAPrisonLifeTests::Middling();
	FDAEscapeContext Judged = Mid;
	Ledger.FillEscapeContext(Lag, Judged);
	const FDAEscapeOdds Odds = FDAPrisonLife::JudgeEscape(Judged, R.Justice.Escape);
	const FDAEscapeOutcome Aborted = Ledger.AttemptEscape(Lag, Mid, Odds.EscapeChance + Odds.AbortChance * 0.5f, R);
	TestTrue(TEXT("Backed off"), Aborted.Result == EDAEscapeResult::Aborted && FMath::IsNearlyEqual(Ledger.FindSentence(Lag)->SecondsLeft, LeftBefore));

	// Out: the sentence is gone, the record counts it and the standing is kept.
	FDAEscapeContext Master = DAPrisonLifeTests::Middling();
	Master.PrimaryLevel = 100;
	const FDAEscapeOutcome Escaped = Ledger.AttemptEscape(Lag, Master, 0.f, R);
	TestTrue(TEXT("Out"), Escaped.Result == EDAEscapeResult::Escaped && Ledger.FindSentence(Lag) == nullptr);
	const FDACriminalHistory* History = Ledger.FindHistory(Lag);
	TestTrue(TEXT("Escape counted, with a name made"), History && History->Escapes == 1 && History->UnderworldStanding > 0.f);
	TestTrue(TEXT("Not serving any more"), Ledger.AttemptEscape(Lag, Master, 0.f, R).Result == EDAEscapeResult::NotServing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPrisonGamblingTest, "DA.Gameplay.Prison.Gambling.SkillAndNerveAgainstTheTable", DAPrisonLifeTests::PrisonFlags)
bool FDAPrisonGamblingTest::RunTest(const FString& Parameters)
{
	const FDAGamblingRules Rules;
	const FDAWagerContext Base = DAPrisonLifeTests::Table();
	const FDAWagerOdds BaseOdds = FDAPrisonLife::JudgeWager(Base, Rules);

	FDAWagerContext C = Base; C.GamblingLevel = 100;
	TestTrue(TEXT("A better gambler wins more"), FDAPrisonLife::JudgeWager(C, Rules).WinChance > BaseOdds.WinChance);
	C = Base; C.bPrison = true;
	TestTrue(TEXT("Prison card sharps are harder than jail drunks"), FDAPrisonLife::JudgeWager(C, Rules).WinChance < BaseOdds.WinChance);
	C = Base; C.Stake = 50; C.Purse = 60;
	TestTrue(TEXT("Nerves: staking most of your purse"), FDAPrisonLife::JudgeWager(C, Rules).WinChance < BaseOdds.WinChance);
	C = Base; C.UnderworldStanding = 15.f;
	TestTrue(TEXT("Nobody cheats a known name"), FDAPrisonLife::JudgeWager(C, Rules).WinChance > BaseOdds.WinChance);
	C = Base; C.HealthFraction = 0.1f;
	TestTrue(TEXT("Battered players play badly"), FDAPrisonLife::JudgeWager(C, Rules).WinChance < BaseOdds.WinChance);
	TestEqual(TEXT("Honest dice are never spotted"), BaseOdds.SpottedChance, 0.f);

	FDAWagerContext Loaded = Base;
	Loaded.bLoadedDice = true;
	const FDAWagerOdds LoadedOdds = FDAPrisonLife::JudgeWager(Loaded, Rules);
	TestTrue(TEXT("Loaded dice win more, but can be spotted"), LoadedOdds.WinChance > BaseOdds.WinChance && LoadedOdds.SpottedChance > 0.f);
	FDAWagerContext Deft = Loaded;
	Deft.PickpocketLevel = 100;
	TestTrue(TEXT("Quick hands are spotted less"), FDAPrisonLife::JudgeWager(Deft, Rules).SpottedChance < LoadedOdds.SpottedChance);
	FDAWagerContext Hot = Loaded;
	Hot.Streak = 3.f;
	const FDAWagerOdds HotOdds = FDAPrisonLife::JudgeWager(Hot, Rules);
	TestTrue(TEXT("A winning streak draws sharper eyes"), HotOdds.SpottedChance > LoadedOdds.SpottedChance && HotOdds.WinChance < LoadedOdds.WinChance);

	// Never a faucet: even maxed out, and even if someone sets MaxWin too high, a win stays below even money.
	FDAGamblingRules Greedy = Rules;
	Greedy.MaxWin = 0.9f;
	FDAWagerContext Best = Loaded;
	Best.GamblingLevel = 100;
	Best.PickpocketLevel = 100;
	Best.UnderworldStanding = 100.f;
	TestTrue(TEXT("Every wager loses coin on average"), FDAPrisonLife::JudgeWager(Best, Greedy).WinChance < 0.5f);

	// Resolve with fixed rolls.
	const FDAWagerResolution Win = FDAPrisonLife::ResolveWager(Base, 0.f, 1.f, Rules);
	TestTrue(TEXT("A win pays double and starts a streak"), Win.bWon && Win.Payout == 20 && Win.StreakAdded > 0.f && Win.StandingChange > 0.f);
	const FDAWagerResolution Loss = FDAPrisonLife::ResolveWager(Base, 1.f, 1.f, Rules);
	TestTrue(TEXT("A loss pays nothing but still teaches"), !Loss.bWon && Loss.Payout == 0 && Loss.LearnWeight > 0.f);
	const FDAWagerResolution Spotted = FDAPrisonLife::ResolveWager(Loaded, 0.f, 0.f, Rules);
	TestTrue(TEXT("Spotted cheating: nothing back and face lost, whatever the dice said"), Spotted.bSpotted && !Spotted.bWon
		&& Spotted.Payout == 0 && Spotted.StandingChange < 0.f);
	FDAWagerContext Small = Base;
	Small.Stake = 1;
	TestTrue(TEXT("Small stakes make less of a name"), FDAPrisonLife::ResolveWager(Small, 1.f, 1.f, Rules).StandingChange < Loss.StandingChange);

	// The ledger keeps the streak (fading) and the standing (lost first from this stretch).
	FDAInfamyRules R;
	const FDAPlayerKey Gambler(FString(TEXT("Gambler")));
	FDAInfamyLedger Ledger = DAPrisonLifeTests::LockedUp(Gambler, R);
	FDAWagerContext Filled;
	TestTrue(TEXT("The ledger fills the table"), Ledger.FillWagerContext(Gambler, Filled) && Filled.bPrison);
	Ledger.NoteWager(Gambler, Win);
	TestTrue(TEXT("Streak kept"), FMath::IsNearlyEqual(Ledger.FindSentence(Gambler)->WinStreak, Win.StreakAdded));
	Ledger.ServeSentence(Gambler, R.Justice.Gambling.StreakHalfLifeSeconds, true, R);
	TestTrue(TEXT("Streak fades"), FMath::IsNearlyEqual(Ledger.FindSentence(Gambler)->WinStreak, Win.StreakAdded * 0.5f, 1e-3f));
	Ledger.Histories.FindOrAdd(Gambler).UnderworldStanding = 5.f;
	Ledger.NoteWager(Gambler, Spotted);
	TestTrue(TEXT("Face lost from the stretch first, then the name"),
		Ledger.FindSentence(Gambler)->UnderworldEarned == 0.f && Ledger.FindHistory(Gambler)->UnderworldStanding < 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPrisonLabourTest, "DA.Gameplay.Prison.Labour.AnHoursWorkDependsOnTheWorker", DAPrisonLifeTests::PrisonFlags)
bool FDAPrisonLabourTest::RunTest(const FString& Parameters)
{
	const FDAPrisonLabourRules Rules;
	FDALabourContext Base;
	Base.SkillLevel = 50;
	const float BaseOutput = FDAPrisonLife::LabourOutput(Base, Rules);

	FDALabourContext C = Base; C.SkillLevel = 1;
	TestTrue(TEXT("A novice does less"), FMath::IsNearlyEqual(FDAPrisonLife::LabourOutput(C, Rules), Rules.NoviceOutput, 1e-4f));
	C = Base; C.SkillLevel = 100;
	TestTrue(TEXT("A master does more"), FMath::IsNearlyEqual(FDAPrisonLife::LabourOutput(C, Rules), Rules.MasterOutput, 1e-4f));
	C = Base; C.SecondsAtIt = Rules.FatigueHalfLifeSeconds;
	TestTrue(TEXT("Tired after an hour"), FMath::IsNearlyEqual(FDAPrisonLife::LabourOutput(C, Rules),
		BaseOutput * (Rules.FatigueFloor + (1.f - Rules.FatigueFloor) * 0.5f), 1e-3f));
	C = Base; C.SecondsAtIt = 100000.f;
	TestTrue(TEXT("Never below the floor"), FDAPrisonLife::LabourOutput(C, Rules) >= BaseOutput * Rules.FatigueFloor - 1e-3f);
	C = Base; C.HealthFraction = 0.f;
	TestTrue(TEXT("Hurt workers do less"), FMath::IsNearlyEqual(FDAPrisonLife::LabourOutput(C, Rules), BaseOutput * Rules.InjuredOutput, 1e-3f));
	C = Base; C.GuardAlertness = 1.f;
	TestTrue(TEXT("Guards credit a troublemaker less"), FDAPrisonLife::LabourOutput(C, Rules) < BaseOutput);
	C = Base; C.bHonestWork = false; C.GuardAlertness = 1.f;
	TestTrue(TEXT("...but that's not what underworld business is about"), FMath::IsNearlyEqual(FDAPrisonLife::LabourOutput(C, Rules), BaseOutput));
	C = Base; C.bHonestWork = false; C.UnderworldStanding = 20.f;
	TestTrue(TEXT("Contacts beget contacts"), FDAPrisonLife::LabourOutput(C, Rules) > BaseOutput);

	// The ledger applies the output, and a change of work is a rest.
	FDAInfamyRules R;
	const FDAPlayerKey Worker(FString(TEXT("Worker")));
	FDAInfamyLedger Ledger = DAPrisonLifeTests::LockedUp(Worker, R);
	Ledger.SetSentenceActivity(Worker, TEXT("Prison_Quarry"), R);
	Ledger.ServeSentence(Worker, 100.f, true, R, nullptr, nullptr, 2.f);
	const FDASentence* Sentence = Ledger.FindSentence(Worker);
	TestTrue(TEXT("Twice the output, twice the time cut (0.5 x 2 x 100)"), Sentence && FMath::IsNearlyEqual(Sentence->SecondsCutByActivities, 100.f, 0.01f));
	TestTrue(TEXT("Time at the quarry counted"), Sentence && FMath::IsNearlyEqual(Sentence->SecondsAtActivity, 100.f));
	Ledger.SetSentenceActivity(Worker, TEXT("Prison_Workshop"), R);
	TestTrue(TEXT("A change of work is a rest"), Ledger.FindSentence(Worker)->SecondsAtActivity == 0.f);
	TestTrue(TEXT("Every default activity names its skill"), R.Justice.Activities.Num() > 0
		&& !R.Justice.Activities.ContainsByPredicate([](const FDASentenceActivity& A) { return A.SkillId.IsNone(); }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPrisonPersistenceTest, "DA.Gameplay.Prison.Persistence.GuardsWorkStreakAndBreaksSurviveRestart", DAPrisonLifeTests::PrisonFlags)
bool FDAPrisonPersistenceTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R;
	const FDAPlayerKey Lag(FString(TEXT("Lag")));
	FDAInfamyLedger Ledger = DAPrisonLifeTests::LockedUp(Lag, R);
	Ledger.SetSentenceActivity(Lag, TEXT("Prison_Cards"), R);
	Ledger.ServeSentence(Lag, 120.f, true, R);
	Ledger.AttemptEscape(Lag, DAPrisonLifeTests::Middling(), 1.f, R);
	FDAWagerResolution Win;
	Win.StreakAdded = 2.f;
	Ledger.NoteWager(Lag, Win);
	Ledger.Histories.FindOrAdd(Lag).Escapes = 2;

	TArray<uint8> Bytes;
	const FDABountyPayouts Payouts;
	DAInfamyPersistence::Write(Ledger, Payouts, 0.0, Bytes);
	FDAInfamyLedger Loaded;
	FDABountyPayouts LoadedPayouts;
	FString Error;
	if (!TestTrue(TEXT("Loads"), DAInfamyPersistence::Read(DAInfamyPersistence::SectionVersion, Bytes, 0.0, Loaded, LoadedPayouts, Error)))
	{
		AddError(Error);
		return false;
	}
	const FDASentence* Was = Ledger.FindSentence(Lag);
	const FDASentence* Back = Loaded.FindSentence(Lag);
	TestTrue(TEXT("Sentence back"), Was && Back);
	if (Was && Back)
	{
		TestEqual(TEXT("Guards' alertness kept"), Back->GuardAlertness, Was->GuardAlertness, 1e-5f);
		TestEqual(TEXT("Time at the tables kept"), Back->SecondsAtActivity, Was->SecondsAtActivity, 1e-5f);
		TestEqual(TEXT("Streak kept"), Back->WinStreak, Was->WinStreak, 1e-5f);
	}
	const FDACriminalHistory* History = Loaded.FindHistory(Lag);
	TestTrue(TEXT("Breaks kept"), History && History->Escapes == 2 && History->FailedEscapes == 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
