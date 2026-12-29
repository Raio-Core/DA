// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// A year of the whole Sundered Reach, headless: every settlement founded as the map founds it, the NPC simulation,
// farms, food sharing, NPC market trading and village plight stepped together for four seasons, then checked for famine,
// extinction, dead trades, empty grain stores, coin or item leaks, and settlements that fall below healthy and recover.
// See DAWorldYearHarness.h, Docs/TDD/07-NPC-Simulation.md and Docs/TDD/28-Village-Plight.md.
// Run: Automation RunTests DA.Simulation.WorldYear

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/DAWorldYearHarness.h"

namespace DAWorldYearTests
{
	/** What a living world must still have after a year. Loosening these hides a famine; fix the tuning instead. */
	struct FSurvivalRules
	{
		/** Share of the founders still alive at the end. */
		double MinAliveShare = 0.9;
		/** Share of the living allowed to be starving (Hunger at zero for two sim days) at any season's end. */
		double MaxStarvingShare = 0.1;
		/** Food eaten per living NPC per sim day, every season. Staying fed takes about two; one is the floor of a famine. */
		double MinMealsPerNpcDay = 1.0;
		/** Share of the founding flock that must be alive at every season's end (births count, so a healthy flock is well over 1). */
		double MinFlockShare = 0.9;
		/** Share of the hen runs allowed to stand empty at any season's end: a run that dies out never refills by itself. */
		double MaxEmptyPenShare = 0.05;
		/**
		 * Report-only: a breach is logged as a warning with its numbers instead of failing the test. Off since the food
		 * economy fix, so a tuning change that brings back a famine fails the build. Conservation is never report-only.
		 */
		bool bReportOnly = false;
	};

	/**
	 * What a living world's plight must look like after a year with nobody answering its pleas: some settlements fall below
	 * healthy and some of those climb back on their own, but trouble never takes most of the map at once.
	 */
	struct FPlightRules
	{
		/** Share of settlements that must fall below healthy at least once: a world where nothing ever goes wrong asks nothing of players. */
		double MinDippedShare = 0.1;
		/** Share of those that must recover on their own within the year. */
		double MinRecoveredShare = 0.25;
		/** Most of the settlements below healthy on any one day. */
		double MaxDistressedShare = 0.4;
	};

	void CheckPlight(FAutomationTestBase& Test, const DAWorldYear::FYearResult& Result, const FPlightRules& Rules)
	{
		if (Result.Sites <= 0)
		{
			return;
		}
		Test.TestTrue(*FString::Printf(TEXT("Plight: %d of %d settlements fell below healthy, at least %.0f%%"), Result.VillagesDipped, Result.Sites,
			Rules.MinDippedShare * 100.0), Result.VillagesDipped >= Rules.MinDippedShare * Result.Sites);
		Test.TestTrue(*FString::Printf(TEXT("Plight: %d of the %d that fell recovered on their own, at least %.0f%%"), Result.VillagesRecovered,
			Result.VillagesDipped, Rules.MinRecoveredShare * 100.0), Result.VillagesRecovered >= Rules.MinRecoveredShare * Result.VillagesDipped);
		Test.TestTrue(*FString::Printf(TEXT("Plight: at most %d settlements below healthy at once, at most %.0f%%"), Result.MostDistressedAtOnce,
			Rules.MaxDistressedShare * 100.0), Result.MostDistressedAtOnce <= Rules.MaxDistressedShare * Result.Sites);
	}

	bool LoadSitesOrFail(FAutomationTestBase& Test, TArray<DAWorldYear::FSite>& OutSites)
	{
		FString Error;
		if (!DAWorldYear::LoadSites(DAWorldYear::GetSitesFilePath(), OutSites, Error))
		{
			Test.AddError(FString::Printf(TEXT("Could not read the settlement sites: %s"), *Error));
			return false;
		}
		return true;
	}

	/** Coin and items must add up whatever the tuning; a leak here is a bug, not a balance problem. */
	void CheckConservation(FAutomationTestBase& Test, const DAWorldYear::FYearResult& Result)
	{
		Test.TestTrue(TEXT("Every coin is in a purse, an escrow, a claim, or was taken as a fee, all year"), Result.bCoinConserved);
		Test.TestTrue(TEXT("Items change only by crafting, eating and farming, never in market visits"), Result.bItemsConserved);
		if (!Result.ConservationError.IsEmpty())
		{
			Test.AddError(Result.ConservationError);
		}
	}

	/** The survival invariants, each named with its numbers so a breach says what went wrong and when. */
	void CheckSurvival(FAutomationTestBase& Test, const DAWorldYear::FYearResult& Result, const FSurvivalRules& Rules)
	{
		int32 Breaches = 0;
		auto Expect = [&Test, &Rules, &Breaches](bool bHolds, const FString& What)
		{
			if (bHolds)
			{
				return;
			}
			++Breaches;
			if (Rules.bReportOnly)
			{
				Test.AddWarning(TEXT("Survival (report-only): ") + What);
			}
			else
			{
				Test.AddError(TEXT("Survival: ") + What);
			}
		};
		Expect(Result.Seasons.Num() >= 4, FString::Printf(TEXT("the year produced %d season reports, expected 4"), Result.Seasons.Num()));
		for (const DAWorldYear::FSeasonReport& Season : Result.Seasons)
		{
			const FString When = FString::Printf(TEXT("season ending day %d"), Season.Day);
			Expect(Season.RegionsEmpty == 0, FString::Printf(TEXT("%d settlements died out (%s)"), Season.RegionsEmpty, *When));
			const double StarvingShare = Season.Alive > 0 ? static_cast<double>(Season.Starving) / Season.Alive : 1.0;
			Expect(StarvingShare <= Rules.MaxStarvingShare, FString::Printf(TEXT("%d of %d living are starving, over %.0f%% (%s)"),
				Season.Starving, Season.Alive, Rules.MaxStarvingShare * 100.0, *When));
			Expect(Season.MealsPerNpcDay() >= Rules.MinMealsPerNpcDay, FString::Printf(TEXT("%.2f meals per NPC per day, under %.1f (%s)"),
				Season.MealsPerNpcDay(), Rules.MinMealsPerNpcDay, *When));
			Expect(Season.AnimalsHeld >= Rules.MinFlockShare * Result.AnimalsFounded, FString::Printf(TEXT("%d farm animals left of %d founded, under %.0f%%, %lld died (%s)"),
				Season.AnimalsHeld, Result.AnimalsFounded, Rules.MinFlockShare * 100.0, Season.AnimalsDied, *When));
			Expect(Season.PensEmpty <= Rules.MaxEmptyPenShare * Result.PensFounded, FString::Printf(TEXT("%d of %d pens stand empty, over %.0f%% (%s): %s"),
				Season.PensEmpty, Result.PensFounded, Rules.MaxEmptyPenShare * 100.0, *When, *Season.PensEmptyWhere));
			// With no players, ore comes only from the village iron seams and timber from the woodlots, worked by labourers
			// whose tools wear out there and are bought anew from the smith. Every season must see ore dug and tools forged.
			Expect(Season.OreWorked > 0, FString::Printf(TEXT("no ore was dug at the village workings (%s)"), *When));
			Expect(Season.ToolsMade > 0, FString::Printf(TEXT("smiths made no tools (%s): %lld ore dug, %lld logs cut, %lld tools worn out"),
				*When, Season.OreWorked, Season.LogsWorked, Season.ToolsWorn));
			Expect(Season.GrainHeld > 0, FString::Printf(TEXT("no grain is stored anywhere (%s)"), *When));
		}
		if (!Result.Seasons.IsEmpty())
		{
			const DAWorldYear::FSeasonReport& Last = Result.Seasons.Last();
			Expect(Last.Alive >= Rules.MinAliveShare * Result.Founded, FString::Printf(TEXT("%d of %d founders alive after a year, under %.0f%%"),
				Last.Alive, Result.Founded, Rules.MinAliveShare * 100.0));
		}
		Test.AddInfo(FString::Printf(TEXT("Survival checks: %d breach(es)%s."), Breaches, Rules.bReportOnly ? TEXT(", report-only") : TEXT("")));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldYearSitesTest, "DA.Simulation.WorldYear.SitesFileFoundsEverySettlement", DALivelihoodTests::Flags)
bool FDAWorldYearSitesTest::RunTest(const FString& Parameters)
{
	TArray<DAWorldYear::FSite> Sites;
	if (!DAWorldYearTests::LoadSitesOrFail(*this, Sites))
	{
		return false;
	}
	TSet<FName> Regions;
	int32 Expected = 0;
	for (const DAWorldYear::FSite& Site : Sites)
	{
		int32 People = 0;
		for (const FDASettlementRole& Role : DAWorldYear::GetFoundingRoles(Site.Kind))
		{
			People += Role.Count;
		}
		TestTrue(*FString::Printf(TEXT("%s (%s) starts with people"), *Site.Id.ToString(), *Site.Kind.ToString()), People > 0);
		TestFalse(*FString::Printf(TEXT("%s has a unique region"), *Site.Id.ToString()), Regions.Contains(DAWorldYear::MakeRegion(Site.Id)));
		Regions.Add(DAWorldYear::MakeRegion(Site.Id));
		Expected += People;
	}

	// Found them and stop before the first step: every founder must be a living NPC with a known archetype.
	DAWorldYear::FConfig Config;
	Config.Days = 1;
	const DAWorldYear::FYearResult Result = DAWorldYear::RunYear(Config, Sites);
	TestEqual(TEXT("Every site is founded"), Result.Sites, Sites.Num());
	TestEqual(TEXT("Every founder has an archetype (none skipped)"), Result.Founded, Expected);
	AddInfo(FString::Printf(TEXT("%d sites, %d founders."), Sites.Num(), Result.Founded));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldYearFoundedTest, "DA.Simulation.WorldYear.FoundedWorldSurvivesAYear", DALivelihoodTests::Flags)
bool FDAWorldYearFoundedTest::RunTest(const FString& Parameters)
{
	// The Sundered Reach as Scripts/editor/place_settlements.py founds it, each settlement with the farm it plans for
	// itself, neighbours sharing food, NPC trading on and no players.
	TArray<DAWorldYear::FSite> Sites;
	if (!DAWorldYearTests::LoadSitesOrFail(*this, Sites))
	{
		return false;
	}
	const DAWorldYear::FYearResult Result = DAWorldYear::RunYear(DAWorldYear::FConfig(), Sites);
	AddInfo(Result.Describe());
	DAWorldYearTests::CheckConservation(*this, Result);
	DAWorldYearTests::CheckSurvival(*this, Result, DAWorldYearTests::FSurvivalRules());
	DAWorldYearTests::CheckPlight(*this, Result, DAWorldYearTests::FPlightRules());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldYearRoutinesTest, "DA.Simulation.WorldYear.RoutinesFeedTheWorldForAYear", DALivelihoodTests::Flags)
bool FDAWorldYearRoutinesTest::RunTest(const FString& Parameters)
{
	// The same year with everyone sleeping at night, stopping for meals and going to feasts, as the server runs it. The
	// fields must still be worked enough to feed everyone. If this fails and the year above passes, give the Farmhand
	// routine more Work hours or lower SunFollow (DANpcRoutine.cpp, MakeDefaults).
	TArray<DAWorldYear::FSite> Sites;
	if (!DAWorldYearTests::LoadSitesOrFail(*this, Sites))
	{
		return false;
	}
	DAWorldYear::FConfig Config;
	Config.bRoutines = true;
	const DAWorldYear::FYearResult Result = DAWorldYear::RunYear(Config, Sites);
	AddInfo(Result.Describe());
	DAWorldYearTests::CheckConservation(*this, Result);
	DAWorldYearTests::CheckSurvival(*this, Result, DAWorldYearTests::FSurvivalRules());
	DAWorldYearTests::CheckPlight(*this, Result, DAWorldYearTests::FPlightRules());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldYearDeterminismTest, "DA.Simulation.WorldYear.YearIsDeterministic", DALivelihoodTests::Flags)
bool FDAWorldYearDeterminismTest::RunTest(const FString& Parameters)
{
	// Same sites, same settings, same result to the last coin: a failure here makes every other number untrustworthy.
	TArray<DAWorldYear::FSite> Sites;
	if (!DAWorldYearTests::LoadSitesOrFail(*this, Sites))
	{
		return false;
	}
	DAWorldYear::FConfig Config;
	Config.MaxSites = 6;
	Config.Days = 30;
	const DAWorldYear::FYearResult First = DAWorldYear::RunYear(Config, Sites);
	const DAWorldYear::FYearResult Second = DAWorldYear::RunYear(Config, Sites);
	TestEqual(TEXT("Two runs end in the same state"), First.StateHash, Second.StateHash);
	bool bSameSeasons = First.Seasons.Num() == Second.Seasons.Num();
	for (int32 Index = 0; bSameSeasons && Index < First.Seasons.Num(); ++Index)
	{
		const DAWorldYear::FSeasonReport& A = First.Seasons[Index];
		const DAWorldYear::FSeasonReport& B = Second.Seasons[Index];
		bSameSeasons = A.Day == B.Day && A.Alive == B.Alive && A.Starving == B.Starving && A.FoodEaten == B.FoodEaten
			&& A.ToolsMade == B.ToolsMade && A.FoodHeld == B.FoodHeld && A.GrainHeld == B.GrainHeld && A.UnitsTraded == B.UnitsTraded
			&& A.Raids == B.Raids && A.Outbreaks == B.Outbreaks && A.VillagesDistressed == B.VillagesDistressed && A.LowestWellbeing == B.LowestWellbeing;
	}
	TestTrue(TEXT("And report the same seasons"), bSameSeasons);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldYearStepTest, "DA.Simulation.WorldYear.CoarseStepMatchesServerStep", DALivelihoodTests::Flags)
bool FDAWorldYearStepTest::RunTest(const FString& Parameters)
{
	// The year runs on 5-minute steps; the server runs 1-minute steps. Over a month of a few settlements the two
	// must tell the same story, or the year test would be measuring its own step size.
	TArray<DAWorldYear::FSite> Sites;
	if (!DAWorldYearTests::LoadSitesOrFail(*this, Sites))
	{
		return false;
	}
	DAWorldYear::FConfig Config;
	Config.MaxSites = 6;
	Config.Days = 30;
	const DAWorldYear::FYearResult Coarse = DAWorldYear::RunYear(Config, Sites);
	Config.StepSimSeconds = 60.0;
	const DAWorldYear::FYearResult Fine = DAWorldYear::RunYear(Config, Sites);
	AddInfo(TEXT("5-minute steps:\n") + Coarse.Describe());
	AddInfo(TEXT("1-minute steps:\n") + Fine.Describe());
	if (!TestEqual(TEXT("Same number of reports"), Coarse.Seasons.Num(), Fine.Seasons.Num()))
	{
		return false;
	}
	for (int32 Index = 0; Index < Coarse.Seasons.Num(); ++Index)
	{
		const DAWorldYear::FSeasonReport& C = Coarse.Seasons[Index];
		const DAWorldYear::FSeasonReport& F = Fine.Seasons[Index];
		TestEqual(*FString::Printf(TEXT("Report %d: same number alive"), Index), C.Alive, F.Alive);
		// Many villagers hover at the two-day starving line while neighbours feed them a unit at a time, so a farm job or a
		// shared meal landing minutes apart moves people across it (36 vs 22 of 104 here) while meals eaten match to the
		// hundredth. A step that changed the story would move far more than that.
		TestTrue(*FString::Printf(TEXT("Report %d: starving within 15%% of the founders (%d vs %d)"), Index, C.Starving, F.Starving),
			FMath::Abs(C.Starving - F.Starving) <= FMath::Max(1, Coarse.Founded * 15 / 100));
		TestTrue(*FString::Printf(TEXT("Report %d: meals per NPC per day within 15%% (%.2f vs %.2f)"), Index, C.MealsPerNpcDay(), F.MealsPerNpcDay()),
			FMath::Abs(C.MealsPerNpcDay() - F.MealsPerNpcDay()) <= 0.15 * FMath::Max(0.5, F.MealsPerNpcDay()));
	}
	DAWorldYearTests::CheckConservation(*this, Coarse);
	DAWorldYearTests::CheckConservation(*this, Fine);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
