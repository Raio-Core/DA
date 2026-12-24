// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the justice rules: kinds of crime, jail or prison, prison activities and the criminal history that
// the world reacts to. Plain data (FDAInfamyLedger, DAInfamyPersistence): no world, actor or network.
// Run: Window > Test Automation, filter "DA.Gameplay.Justice", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Justice;Quit" -unattended -nullrhi -nosound
//
// Everything is qualified with DAJusticeTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Infamy/DABountyPayouts.h"
#include "Infamy/DAInfamyLedger.h"
#include "Infamy/DAInfamyTypes.h"
#include "Infamy/DAJusticeTypes.h"
#include "Persistence/DAInfamyPersistence.h"

namespace DAJusticeTests
{
	constexpr EAutomationTestFlags JusticeFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr float JusticeTolerance = 0.01f;

	const FName CrownLand(TEXT("Faction_EmberCrown"));
	const FName ClanLand(TEXT("Faction_Wyrdkin"));

	FDAPlayerKey PlayerKey(const TCHAR* Name)
	{
		return FDAPlayerKey(FString(Name));
	}

	bool NotAssociated(const FDAPlayerKey&, const FDAPlayerKey&)
	{
		return false;
	}

	/** A crime seen at the time, in Land, out of town. */
	FDACrimeReport SeenCrime(const FDAPlayerKey& Offender, EDACrimeKind Kind, float Magnitude, FName Land, double Time = 0.0)
	{
		FDACrimeReport Report;
		Report.Offender = Offender;
		Report.Kind = Kind;
		Report.Magnitude = Magnitude;
		Report.Law.Jurisdiction = Land;
		Report.Witnessing = EDAKillWitnessing::Witnessed;
		Report.Time = Time;
		return Report;
	}

	/** A player kill of a much weaker victim in the borderland of Land: 120 infamy with the default rules. */
	FDAKillReport WeakVictimKill(const FDAPlayerKey& Killer, const FDAPlayerKey& Victim, FName Land, double Time = 0.0)
	{
		FDAKillReport Report;
		Report.Killer = Killer;
		Report.Victim = Victim;
		Report.ZoneTier = EDAZoneRiskTier::Partial;
		Report.bHasPowerGap = true;
		Report.KillerPower = 20.f;
		Report.VictimPower = 10.f;
		Report.Time = Time;
		Report.Law.Jurisdiction = Land;
		return Report;
	}

	const FDAPvPSeasonModifiers NoSeason;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeRulesTest, "DA.Gameplay.Justice.Rules.DefaultsAreValidAndRankCrimes", DAJusticeTests::JusticeFlags)
bool FDAJusticeRulesTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R;
	FString Error;
	TestTrue(TEXT("Default rules validate"), R.Validate(Error));
	TestTrue(TEXT("Murder is worse than theft"), R.Justice.GetSeverity(EDACrimeKind::Murder) > R.Justice.GetSeverity(EDACrimeKind::Theft));
	TestTrue(TEXT("Worse picks murder"), R.Justice.Worse(EDACrimeKind::Theft, EDACrimeKind::Murder) == EDACrimeKind::Murder);
	TestTrue(TEXT("Theft is jail"), FDAInfamyLedger::ChooseConfinement(R, EDACrimeKind::Theft, 50.f) == EDASentenceKind::Jail);
	TestTrue(TEXT("Murder is prison"), FDAInfamyLedger::ChooseConfinement(R, EDACrimeKind::Murder, 50.f) == EDASentenceKind::Prison);
	TestTrue(TEXT("A long list of thefts is prison too"), FDAInfamyLedger::ChooseConfinement(R, EDACrimeKind::Theft, 300.f) == EDASentenceKind::Prison);

	bool bJailActivity = false;
	int32 PrisonActivities = 0;
	int32 JailActivities = 0;
	for (const FDASentenceActivity& Activity : R.Justice.Activities)
	{
		JailActivities += Activity.bAllowedInJail ? 1 : 0;
		PrisonActivities += Activity.bAllowedInPrison ? 1 : 0;
		bJailActivity |= Activity.bAllowedInJail && Activity.ExtraSecondsPerSecond > 0.f;
	}
	TestTrue(TEXT("Jail has honest work that shortens it"), bJailActivity);
	TestTrue(TEXT("Prison has far more to do than jail"), PrisonActivities > JailActivities);

	FDAInfamyRules Broken;
	const FDASentenceActivity Copy = Broken.Justice.Activities[0];
	Broken.Justice.Activities.Add(Copy);
	TestFalse(TEXT("A duplicated activity ID is refused"), Broken.Validate(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeCrimeKindTest, "DA.Gameplay.Justice.Crimes.KindIsKeptOnInfamyPendingCrimesAndHistory", DAJusticeTests::JusticeFlags)
bool FDAJusticeCrimeKindTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R;
	const FDAPlayerKey Thief = DAJusticeTests::PlayerKey(TEXT("Thief"));
	FDAInfamyLedger Ledger;

	// Seen at the time: infamy now, theft on the record.
	const FDACrimeResolution Seen = Ledger.ResolveCrime(DAJusticeTests::SeenCrime(Thief, EDACrimeKind::Theft, 2.f, DAJusticeTests::CrownLand), R,
		DAJusticeTests::NoSeason, DAJusticeTests::NotAssociated);
	TestEqual(TEXT("Two ordinary thefts' worth"), Seen.InfamyGained, 30.f, DAJusticeTests::JusticeTolerance);
	TestTrue(TEXT("Theft is the worst crime in crown land"), Ledger.GetWorstCrimeInLand(Thief, DAJusticeTests::CrownLand) == EDACrimeKind::Theft);
	const FDACriminalHistory* History = Ledger.FindHistory(Thief);
	TestTrue(TEXT("History knows one theft"), History && History->CountKnown(EDACrimeKind::Theft) == 1);

	// Magnitude is capped, and towns cost more.
	FDACrimeReport Huge = DAJusticeTests::SeenCrime(Thief, EDACrimeKind::Theft, 1000.f, DAJusticeTests::CrownLand);
	TestEqual(TEXT("Magnitude capped at 5"), FDAInfamyLedger::ComputeCrimeInfamy(R, DAJusticeTests::NoSeason, Huge), 75.f, DAJusticeTests::JusticeTolerance);
	Huge.Law.bInTown = true;
	TestEqual(TEXT("In town x1.5"), FDAInfamyLedger::ComputeCrimeInfamy(R, DAJusticeTests::NoSeason, Huge), 112.5f, DAJusticeTests::JusticeTolerance);

	// Unseen out in the country: it waits, as a theft.
	FDACrimeReport Unseen = DAJusticeTests::SeenCrime(Thief, EDACrimeKind::Theft, 1.f, DAJusticeTests::ClanLand, 10.0);
	Unseen.Witnessing = EDAKillWitnessing::Unwitnessed;
	Unseen.Victim = DAJusticeTests::PlayerKey(TEXT("Mark"));
	const FDACrimeResolution Waiting = Ledger.ResolveCrime(Unseen, R, DAJusticeTests::NoSeason, DAJusticeTests::NotAssociated);
	TestEqual(TEXT("No infamy yet"), Waiting.InfamyGained, 0.f, DAJusticeTests::JusticeTolerance);
	const FDAPendingCrime* Pending = Ledger.FindPendingCrime(Waiting.PendingCrimeId);
	TestTrue(TEXT("Pending as a theft"), Pending && Pending->Kind == EDACrimeKind::Theft);
	FDACrimeReportResult Reported;
	TestTrue(TEXT("Reported"), Ledger.ReportCrime(Waiting.PendingCrimeId, EDACrimeReportSource::Victim, 20.0, R, DAJusticeTests::NoSeason, Reported));
	TestTrue(TEXT("The report says theft, in clan land"), Reported.Kind == EDACrimeKind::Theft && Reported.Law.Jurisdiction == DAJusticeTests::ClanLand);
	TestTrue(TEXT("Theft now owed in clan land"), Ledger.GetWorstCrimeInLand(Thief, DAJusticeTests::ClanLand) == EDACrimeKind::Theft);

	// A kill is murder, and murder outranks theft in the same land.
	Ledger.ResolveKill(DAJusticeTests::WeakVictimKill(Thief, DAJusticeTests::PlayerKey(TEXT("Victim")), DAJusticeTests::CrownLand, 30.0), R,
		DAJusticeTests::NoSeason, DAJusticeTests::NotAssociated);
	TestTrue(TEXT("Murder is now the worst in crown land"), Ledger.GetWorstCrimeInLand(Thief, DAJusticeTests::CrownLand) == EDACrimeKind::Murder);
	TestTrue(TEXT("Clan land is still only theft"), Ledger.GetWorstCrimeInLand(Thief, DAJusticeTests::ClanLand) == EDACrimeKind::Theft);

	// Nothing for crimes against oneself or one's own side.
	FDACrimeReport Self = DAJusticeTests::SeenCrime(Thief, EDACrimeKind::Assault, 1.f, DAJusticeTests::CrownLand);
	Self.Victim = Thief;
	TestEqual(TEXT("No crime against oneself"), Ledger.ResolveCrime(Self, R, DAJusticeTests::NoSeason, DAJusticeTests::NotAssociated).InfamyGained, 0.f,
		DAJusticeTests::JusticeTolerance);
	FDACrimeReport Friend = DAJusticeTests::SeenCrime(Thief, EDACrimeKind::Assault, 1.f, DAJusticeTests::CrownLand);
	Friend.Victim = DAJusticeTests::PlayerKey(TEXT("Guildmate"));
	TestEqual(TEXT("No crime against one's own side"),
		Ledger.ResolveCrime(Friend, R, DAJusticeTests::NoSeason, [](const FDAPlayerKey&, const FDAPlayerKey&) { return true; }).InfamyGained, 0.f,
		DAJusticeTests::JusticeTolerance);

	// Settling a land's whole share forgets its crime kind.
	Ledger.ReduceInfamyInLand(Thief, DAJusticeTests::ClanLand, 1000.f, R);
	TestTrue(TEXT("Clan land forgotten once settled"), Ledger.GetWorstCrimeInLand(Thief, DAJusticeTests::ClanLand) == EDACrimeKind::Unknown);
	const FDAInfamyRecord* Record = Ledger.FindRecord(Thief);
	TestTrue(TEXT("No stale kind left for clan land"), Record && !Record->WorstCrimeByLand.Contains(DAJusticeTests::ClanLand));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeConfinementTest, "DA.Gameplay.Justice.Sentence.TheftIsJailAndMurderIsLongerPrison", DAJusticeTests::JusticeFlags)
bool FDAJusticeConfinementTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R;
	const FDAPlayerKey Thief = DAJusticeTests::PlayerKey(TEXT("Thief"));
	const FDAPlayerKey Killer = DAJusticeTests::PlayerKey(TEXT("Killer"));
	FDAInfamyLedger Ledger;
	Ledger.ResolveCrime(DAJusticeTests::SeenCrime(Thief, EDACrimeKind::Theft, 4.f, DAJusticeTests::CrownLand), R, DAJusticeTests::NoSeason,
		DAJusticeTests::NotAssociated);
	Ledger.ResolveKill(DAJusticeTests::WeakVictimKill(Killer, DAJusticeTests::PlayerKey(TEXT("Victim")), DAJusticeTests::CrownLand), R,
		DAJusticeTests::NoSeason, DAJusticeTests::NotAssociated);

	// Asking for prison with only theft on the record still gets jail: the crimes decide.
	float ThiefSeconds = 0.f;
	TestTrue(TEXT("Thief locked up"), Ledger.StartSentence(Thief, DAJusticeTests::CrownLand, EDASentenceKind::Prison, R, ThiefSeconds)
		== EDARedemptionResult::Success);
	const FDASentence* ThiefSentence = Ledger.FindSentence(Thief);
	TestTrue(TEXT("...in jail, for theft"), ThiefSentence && ThiefSentence->Kind == EDASentenceKind::Jail && ThiefSentence->Crime == EDACrimeKind::Theft);
	TestEqual(TEXT("60 infamy x 6 s"), ThiefSeconds, 360.f, DAJusticeTests::JusticeTolerance);

	// A killer can't take the hindered way out, and asking for jail gets prison.
	float KillerSeconds = 0.f;
	TestTrue(TEXT("Hindered refused for murder"), Ledger.StartSentence(Killer, DAJusticeTests::CrownLand, EDASentenceKind::Hindered, R, KillerSeconds)
		== EDARedemptionResult::TooSeriousForHindered);
	TestNull(TEXT("No sentence from the refusal"), Ledger.FindSentence(Killer));
	TestTrue(TEXT("Killer locked up"), Ledger.StartSentence(Killer, DAJusticeTests::CrownLand, EDASentenceKind::Jail, R, KillerSeconds)
		== EDARedemptionResult::Success);
	const FDASentence* KillerSentence = Ledger.FindSentence(Killer);
	TestTrue(TEXT("...in prison, for murder"), KillerSentence && KillerSentence->Kind == EDASentenceKind::Prison
		&& KillerSentence->Crime == EDACrimeKind::Murder);
	TestEqual(TEXT("120 infamy x 18 s x 1.5 for murder"), KillerSeconds, 3240.f, DAJusticeTests::JusticeTolerance);
	TestTrue(TEXT("Prison is longer than jail for the same infamy"),
		FDAInfamyLedger::GetSentenceSeconds(R, EDASentenceKind::Prison, 60.f, EDACrimeKind::Theft)
			> FDAInfamyLedger::GetSentenceSeconds(R, EDASentenceKind::Jail, 60.f, EDACrimeKind::Theft));
	TestEqual(TEXT("Prison has a floor"), FDAInfamyLedger::GetSentenceSeconds(R, EDASentenceKind::Prison, 1.f, EDACrimeKind::Murder),
		R.Justice.MinPrisonSeconds, DAJusticeTests::JusticeTolerance);
	TestEqual(TEXT("Prison has a cap"), FDAInfamyLedger::GetSentenceSeconds(R, EDASentenceKind::Prison, 5000.f, EDACrimeKind::Murder),
		R.Justice.MaxPrisonSeconds, DAJusticeTests::JusticeTolerance);

	// Prison is served in place, online only: time out of place (or offline, which never calls ServeSentence) counts for nothing.
	bool bEnded = false;
	TestEqual(TEXT("Away from the walls: nothing"), Ledger.ServeSentence(Killer, 5000.f, false, R, &bEnded), 0.f, DAJusticeTests::JusticeTolerance);
	TestTrue(TEXT("Still all to serve"), !bEnded && FMath::IsNearlyEqual(Ledger.FindSentence(Killer)->SecondsLeft, 3240.f, 0.01f));

	// With prison turned off, everything is jail again.
	FDAInfamyRules NoPrison;
	NoPrison.Justice.bEnablePrison = false;
	TestTrue(TEXT("Prison off: murder is jail"), FDAInfamyLedger::ChooseConfinement(NoPrison, EDACrimeKind::Murder, 500.f) == EDASentenceKind::Jail);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeActivityTest, "DA.Gameplay.Justice.Sentence.ActivitiesShortenTimeUpToTheCapAndBuildStanding", DAJusticeTests::JusticeFlags)
bool FDAJusticeActivityTest::RunTest(const FString& Parameters)
{
	// At most a quarter of a sentence can be cut, so the cap shows quickly.
	FDAInfamyRules R;
	R.Justice.MaxActivityReductionShare = 0.25f;
	const FDAPlayerKey Killer = DAJusticeTests::PlayerKey(TEXT("Killer"));
	const FDAPlayerKey Thief = DAJusticeTests::PlayerKey(TEXT("Thief"));
	FDAInfamyLedger Ledger;
	Ledger.ResolveKill(DAJusticeTests::WeakVictimKill(Killer, DAJusticeTests::PlayerKey(TEXT("Victim")), DAJusticeTests::CrownLand), R,
		DAJusticeTests::NoSeason, DAJusticeTests::NotAssociated);
	Ledger.ResolveCrime(DAJusticeTests::SeenCrime(Thief, EDACrimeKind::Theft, 1.f, DAJusticeTests::CrownLand), R, DAJusticeTests::NoSeason,
		DAJusticeTests::NotAssociated);

	TestTrue(TEXT("No activity without a sentence"), Ledger.SetSentenceActivity(Killer, TEXT("Prison_Quarry"), R) == EDASentenceActivityResult::NotServing);
	float Seconds = 0.f;
	Ledger.StartSentence(Killer, DAJusticeTests::CrownLand, EDASentenceKind::Jail, R, Seconds);
	TestTrue(TEXT("Unknown activity refused"), Ledger.SetSentenceActivity(Killer, TEXT("Nap"), R) == EDASentenceActivityResult::UnknownActivity);
	TestTrue(TEXT("Jail chores aren't offered in prison"), Ledger.SetSentenceActivity(Killer, TEXT("Jail_Chores"), R)
		== EDASentenceActivityResult::NotAllowedHere);
	TestTrue(TEXT("Quarry work in prison"), Ledger.SetSentenceActivity(Killer, TEXT("Prison_Quarry"), R) == EDASentenceActivityResult::Success);

	// 3240 s sentence; quarry takes 0.5 s extra per second; at most a quarter (810 s) can be cut.
	Ledger.ServeSentence(Killer, 1000.f, true, R);
	const FDASentence* Running = Ledger.FindSentence(Killer);
	TestTrue(TEXT("1000 s of quarry served 1500 s"), Running && FMath::IsNearlyEqual(Running->SecondsLeft, 1740.f, 0.01f));
	Ledger.ServeSentence(Killer, 1000.f, false, R);
	TestTrue(TEXT("Working away from the walls counts for nothing"), Running && FMath::IsNearlyEqual(Running->SecondsLeft, 1740.f, 0.01f));
	Ledger.ServeSentence(Killer, 1000.f, true, R);
	TestTrue(TEXT("The cut stops at the cap"), Running && FMath::IsNearlyEqual(Running->SecondsCutByActivities, 810.f, 0.01f)
		&& FMath::IsNearlyEqual(Running->SecondsLeft, 430.f, 0.01f));

	// Switch to smuggling: no time off, but standing with the underworld.
	TestTrue(TEXT("Smuggling"), Ledger.SetSentenceActivity(Killer, TEXT("Prison_Smuggling"), R) == EDASentenceActivityResult::Success);
	bool bEnded = false;
	FDASentence Served;
	const float Cleared = Ledger.ServeSentence(Killer, 430.f, true, R, &bEnded, &Served);
	TestTrue(TEXT("Served to the end"), bEnded && Cleared > 0.f && Ledger.FindSentence(Killer) == nullptr);
	TestTrue(TEXT("The served sentence comes back, prison for murder"), Served.Kind == EDASentenceKind::Prison && Served.Crime == EDACrimeKind::Murder);
	TestEqual(TEXT("430 s smuggling at 5 an hour"), Served.UnderworldEarned, 5.f * 430.f / 3600.f, 0.001f);

	const FDACriminalHistory* History = Ledger.FindHistory(Killer);
	if (!TestNotNull(TEXT("History kept"), History))
	{
		return false;
	}
	TestEqual(TEXT("One prison term"), History->PrisonTerms, 1);
	TestEqual(TEXT("Served for murder"), History->CountServed(EDACrimeKind::Murder), 1);
	TestEqual(TEXT("Standing kept after release"), History->UnderworldStanding, Served.UnderworldEarned, 0.001f);
	TestEqual(TEXT("Time actually served"), History->SecondsServed, 3240.f - 810.f, 0.01f);
	TestNull(TEXT("Infamy record forgotten..."), Ledger.FindRecord(Killer));
	TestTrue(TEXT("...but the world still knows a murderer"), History->GetKnownFor(R.Justice) == EDACrimeKind::Murder);

	// Jail has less to do: dice, but no yard fights.
	Ledger.StartSentence(Thief, DAJusticeTests::CrownLand, EDASentenceKind::Jail, R, Seconds);
	TestTrue(TEXT("Yard fights are prison only"), Ledger.SetSentenceActivity(Thief, TEXT("Prison_YardFights"), R) == EDASentenceActivityResult::NotAllowedHere);
	TestTrue(TEXT("Dice in jail"), Ledger.SetSentenceActivity(Thief, TEXT("Jail_Dice"), R) == EDASentenceActivityResult::Success);
	TestTrue(TEXT("And stopping"), Ledger.SetSentenceActivity(Thief, NAME_None, R) == EDASentenceActivityResult::Success
		&& Ledger.FindSentence(Thief)->ActivityId.IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeKnownForTest, "DA.Gameplay.Justice.History.KnownForWeighsSeverityAndSentences", DAJusticeTests::JusticeFlags)
bool FDAJusticeKnownForTest::RunTest(const FString& Parameters)
{
	const FDAJusticeRules Rules;
	FDACriminalHistory History;
	TestTrue(TEXT("Nothing known"), History.GetKnownFor(Rules) == EDACrimeKind::Unknown);
	History.CrimesKnown.Add(EDACrimeKind::Theft, 2);
	TestTrue(TEXT("A thief"), History.GetKnownFor(Rules) == EDACrimeKind::Theft);
	History.CrimesKnown.Add(EDACrimeKind::Assault, 1);
	TestTrue(TEXT("Two thefts (6) outweigh one assault (5)"), History.GetKnownFor(Rules) == EDACrimeKind::Theft);
	History.SentencesServed.Add(EDACrimeKind::Assault, 1);
	TestTrue(TEXT("Serving time for assault makes it what they're known for"), History.GetKnownFor(Rules) == EDACrimeKind::Assault);
	History.CrimesKnown.Add(EDACrimeKind::Murder, 1);
	History.CrimesKnown.Add(EDACrimeKind::Theft, 10);
	TestTrue(TEXT("Ten thefts (30) outweigh a murder and an assault term (8, 15)"), History.GetKnownFor(Rules) == EDACrimeKind::Theft);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticePersistenceTest, "DA.Gameplay.Justice.Persistence.KindsSentencesAndHistoriesSurviveRestart", DAJusticeTests::JusticeFlags)
bool FDAJusticePersistenceTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R;
	const FDAPlayerKey Killer = DAJusticeTests::PlayerKey(TEXT("Killer"));
	const FDAPlayerKey Thief = DAJusticeTests::PlayerKey(TEXT("Thief"));
	FDAInfamyLedger Ledger;
	FDABountyPayouts Payouts;
	Ledger.ResolveKill(DAJusticeTests::WeakVictimKill(Killer, DAJusticeTests::PlayerKey(TEXT("Victim")), DAJusticeTests::CrownLand), R,
		DAJusticeTests::NoSeason, DAJusticeTests::NotAssociated);
	Ledger.ResolveCrime(DAJusticeTests::SeenCrime(Killer, EDACrimeKind::Theft, 1.f, DAJusticeTests::ClanLand), R, DAJusticeTests::NoSeason,
		DAJusticeTests::NotAssociated);
	FDACrimeReport Unseen = DAJusticeTests::SeenCrime(Thief, EDACrimeKind::Assault, 1.f, DAJusticeTests::ClanLand, 100.0);
	Unseen.Witnessing = EDAKillWitnessing::Unwitnessed;
	const int64 PendingId = Ledger.ResolveCrime(Unseen, R, DAJusticeTests::NoSeason, DAJusticeTests::NotAssociated).PendingCrimeId;
	float Seconds = 0.f;
	Ledger.StartSentence(Killer, DAJusticeTests::CrownLand, EDASentenceKind::Jail, R, Seconds);
	Ledger.SetSentenceActivity(Killer, TEXT("Prison_Cards"), R);
	Ledger.ServeSentence(Killer, 600.f, true, R);
	Ledger.Histories.FindOrAdd(Thief).JailTerms = 2;
	Ledger.Histories.FindOrAdd(Thief).UnderworldStanding = 1.5f;

	TArray<uint8> Bytes;
	DAInfamyPersistence::Write(Ledger, Payouts, 1000.0, Bytes);
	TArray<uint8> Again;
	DAInfamyPersistence::Write(Ledger, Payouts, 1000.0, Again);
	TestTrue(TEXT("Same data, same bytes"), Bytes == Again);

	FDAInfamyLedger Loaded;
	FDABountyPayouts LoadedPayouts;
	FString Error;
	if (!TestTrue(TEXT("Loads"), DAInfamyPersistence::Read(DAInfamyPersistence::SectionVersion, Bytes, 5.0, Loaded, LoadedPayouts, Error)))
	{
		AddError(Error);
		return false;
	}
	TestTrue(TEXT("Worst crime per land kept"), Loaded.GetWorstCrimeInLand(Killer, DAJusticeTests::CrownLand) == EDACrimeKind::Murder
		&& Loaded.GetWorstCrimeInLand(Killer, DAJusticeTests::ClanLand) == EDACrimeKind::Theft);
	const FDAPendingCrime* BackPending = Loaded.FindPendingCrime(PendingId);
	TestTrue(TEXT("Pending assault with no player victim kept"), BackPending && BackPending->Kind == EDACrimeKind::Assault && !BackPending->Victim.IsValid());
	const FDASentence* BackSentence = Loaded.FindSentence(Killer);
	const FDASentence* Before = Ledger.FindSentence(Killer);
	TestTrue(TEXT("Sentence details kept"), BackSentence && Before && BackSentence->Kind == EDASentenceKind::Prison
		&& BackSentence->Crime == EDACrimeKind::Murder && BackSentence->ActivityId == FName(TEXT("Prison_Cards"))
		&& FMath::IsNearlyEqual(BackSentence->OriginalSeconds, Before->OriginalSeconds, 0.01f)
		&& FMath::IsNearlyEqual(BackSentence->UnderworldEarned, Before->UnderworldEarned, 0.0001f));
	const FDACriminalHistory* BackHistory = Loaded.FindHistory(Thief);
	TestTrue(TEXT("History kept"), BackHistory && BackHistory->JailTerms == 2 && FMath::IsNearlyEqual(BackHistory->UnderworldStanding, 1.5f, 0.0001f));
	const FDACriminalHistory* KillerHistory = Loaded.FindHistory(Killer);
	TestTrue(TEXT("Known crimes kept"), KillerHistory && KillerHistory->CountKnown(EDACrimeKind::Murder) == 1 && KillerHistory->CountKnown(EDACrimeKind::Theft) == 1);

	// An older save (version 3) still loads: pending crimes were kills, sentences are "for something unknown".
	TArray<uint8> Old;
	DAInfamyPersistence::WriteAsVersion(Ledger, Payouts, 1000.0, 3, Old);
	FDAInfamyLedger OldLoaded;
	TestTrue(TEXT("Version 3 loads"), DAInfamyPersistence::Read(3, Old, 5.0, OldLoaded, LoadedPayouts, Error));
	const FDASentence* OldSentence = OldLoaded.FindSentence(Killer);
	TestTrue(TEXT("Old sentence: unknown crime, full time is the time left"), OldSentence && OldSentence->Crime == EDACrimeKind::Unknown
		&& FMath::IsNearlyEqual(OldSentence->OriginalSeconds, OldSentence->SecondsLeft, 0.01f));
	TestTrue(TEXT("Old pending crimes read as murder"), OldLoaded.FindPendingCrime(PendingId) && OldLoaded.FindPendingCrime(PendingId)->Kind == EDACrimeKind::Murder);
	TestEqual(TEXT("No histories in an old save"), OldLoaded.Histories.Num(), 0);

	// A bad kind is refused.
	FDAInfamyLedger Broken = Ledger;
	Broken.PendingCrimes[0].Kind = static_cast<EDACrimeKind>(200);
	DAInfamyPersistence::Write(Broken, Payouts, 1000.0, Bytes);
	FDAInfamyLedger Untouched;
	TestFalse(TEXT("Bad crime kind refused"), DAInfamyPersistence::Read(DAInfamyPersistence::SectionVersion, Bytes, 5.0, Untouched, LoadedPayouts, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeAssaultTest, "DA.Gameplay.Justice.Crimes.FightsWithoutAKillAreAssault", DAJusticeTests::JusticeFlags)
bool FDAJusticeAssaultTest::RunTest(const FString& Parameters)
{
	const FDAInfamyRules R;
	const FDAPlayerKey Bully = DAJusticeTests::PlayerKey(TEXT("Bully"));
	const FDAPlayerKey Mark = DAJusticeTests::PlayerKey(TEXT("Mark"));
	const FDAPlayerKey Brute = DAJusticeTests::PlayerKey(TEXT("Brute"));
	const FDAPlayerKey Prey = DAJusticeTests::PlayerKey(TEXT("Prey"));
	FDALawContext Town;
	Town.Jurisdiction = DAJusticeTests::CrownLand;
	Town.bInTown = true;

	TestTrue(TEXT("Town: assault"), FDAInfamyLedger::IsAssaultHere(R, Town, EDAZoneRiskTier::Full, EDAInfamyTier::Clean));
	TestTrue(TEXT("Borderland: assault"), FDAInfamyLedger::IsAssaultHere(R, FDALawContext(), EDAZoneRiskTier::Partial, EDAInfamyTier::Clean));
	TestFalse(TEXT("Wilds: no crime"), FDAInfamyLedger::IsAssaultHere(R, FDALawContext(), EDAZoneRiskTier::Full, EDAInfamyTier::Clean));
	TestFalse(TEXT("Hitting an outlaw: no crime"), FDAInfamyLedger::IsAssaultHere(R, Town, EDAZoneRiskTier::Safe, EDAInfamyTier::Wanted));

	FDAInfamyLedger Ledger;
	// A beating in town that ends with both alive.
	TestTrue(TEXT("Bully starts a fight"), Ledger.NoteHostileHit(Bully, Mark, 0.0, R));
	Ledger.MarkFightAsAssault(Bully, Mark, Town, FVector(100.0, 0.0, 0.0));
	Ledger.NoteHostileHit(Mark, Bully, 5.0, R);
	// A fight that ends in a kill.
	Ledger.NoteHostileHit(Brute, Prey, 0.0, R);
	Ledger.MarkFightAsAssault(Brute, Prey, Town, FVector::ZeroVector);
	FDAKillReport Kill;
	Kill.Killer = Brute;
	Kill.Victim = Prey;
	Kill.ZoneTier = EDAZoneRiskTier::Partial;
	Kill.Time = 10.0;
	Kill.Law = Town;
	Ledger.ResolveKill(Kill, R, DAJusticeTests::NoSeason, DAJusticeTests::NotAssociated);

	TArray<FDABounty> Expired;
	TArray<FDAInfamyLedger::FAggressionEntry> Assaults;
	Ledger.Expire(100.0, R, Expired, nullptr, &Assaults);
	TestEqual(TEXT("Still going: nothing yet"), Assaults.Num(), 0);
	Ledger.Expire(5.0 + R.AggressionExpirySeconds + 1.0, R, Expired, nullptr, &Assaults);
	if (!TestEqual(TEXT("One assault once it went quiet (the kill was murder instead)"), Assaults.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("The one who started it, against the one they hit, in town"), Assaults[0].Aggressor == Bully && Assaults[0].Defender == Mark
		&& Assaults[0].Law.bInTown && Assaults[0].Location.X == 100.0);

	// The subsystem turns it into a crime like this: assault infamy in the crown's land.
	FDACrimeReport Report;
	Report.Offender = Assaults[0].Aggressor;
	Report.Victim = Assaults[0].Defender;
	Report.Kind = EDACrimeKind::Assault;
	Report.Law = Assaults[0].Law;
	const FDACrimeResolution Result = Ledger.ResolveCrime(Report, R, DAJusticeTests::NoSeason, DAJusticeTests::NotAssociated);
	TestEqual(TEXT("25 x 1.5 in town"), Result.InfamyGained, 37.5f, DAJusticeTests::JusticeTolerance);
	TestTrue(TEXT("Assault on the record"), Ledger.GetWorstCrimeInLand(Bully, DAJusticeTests::CrownLand) == EDACrimeKind::Assault);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAJusticeArcHookTest, "DA.Gameplay.Justice.History.RecordsOpenArcHooks", DAJusticeTests::JusticeFlags)
bool FDAJusticeArcHookTest::RunTest(const FString& Parameters)
{
	const FDAJusticeRules Rules;
	FDACriminalHistory History;
	TestEqual(TEXT("Clean: nothing"), History.GetArcHooks(Rules).Num(), 0);
	History.CrimesKnown.Add(EDACrimeKind::Theft, 1);
	TestFalse(TEXT("One theft: no fence yet"), History.GetArcHooks(Rules).Contains(EDAJusticeArcHook::FenceOffers));
	History.CrimesKnown.Add(EDACrimeKind::Theft, 2);
	TestTrue(TEXT("Two thefts: fences"), History.GetArcHooks(Rules).Contains(EDAJusticeArcHook::FenceOffers));
	History.SentencesServed.Add(EDACrimeKind::Theft, 1);
	TestTrue(TEXT("Served for theft: restitution"), History.GetArcHooks(Rules).Contains(EDAJusticeArcHook::Restitution));
	History.CrimesKnown.Add(EDACrimeKind::Murder, 1);
	TArray<EDAJusticeArcHook> Hooks = History.GetArcHooks(Rules);
	TestTrue(TEXT("A killing: the victims' families"), Hooks.Contains(EDAJusticeArcHook::VictimsFamilies));
	TestFalse(TEXT("One killing: no bounty hunters yet"), Hooks.Contains(EDAJusticeArcHook::BountyHunterInterest));
	History.CrimesKnown.Add(EDACrimeKind::Murder, 2);
	History.PrisonTerms = 1;
	History.UnderworldStanding = 6.f;
	Hooks = History.GetArcHooks(Rules);
	TestTrue(TEXT("Two killings: bounty hunters"), Hooks.Contains(EDAJusticeArcHook::BountyHunterInterest));
	TestTrue(TEXT("Prison: ex-prisoner"), Hooks.Contains(EDAJusticeArcHook::ExPrisoner));
	TestTrue(TEXT("Standing: underworld work"), Hooks.Contains(EDAJusticeArcHook::UnderworldWork));

	// A killer's ledger opens the families' hook through the kill itself.
	const FDAInfamyRules R;
	FDAInfamyLedger Ledger;
	Ledger.ResolveKill(DAJusticeTests::WeakVictimKill(DAJusticeTests::PlayerKey(TEXT("Killer")), DAJusticeTests::PlayerKey(TEXT("Victim")),
		DAJusticeTests::CrownLand), R, DAJusticeTests::NoSeason, DAJusticeTests::NotAssociated);
	const FDACriminalHistory* Killer = Ledger.FindHistory(DAJusticeTests::PlayerKey(TEXT("Killer")));
	TestTrue(TEXT("Kill on the record opens the families"), Killer && Killer->GetArcHooks(R.Justice).Contains(EDAJusticeArcHook::VictimsFamilies));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
