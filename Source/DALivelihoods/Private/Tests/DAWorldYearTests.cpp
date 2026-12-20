// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// A year of the whole Sundered Reach, headless: every settlement founded as the map founds it, the NPC simulation,
// farms and NPC market trading stepped together for four seasons, then checked for famine, extinction, dead trades,
// empty grain stores and coin or item leaks. See DAWorldYearHarness.h and Docs/TDD/07-NPC-Simulation.md.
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
	};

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

	/** The survival invariants, each named with its numbers so a failure says what went wrong and when. */
	void CheckSurvival(FAutomationTestBase& Test, const DAWorldYear::FYearResult& Result, const FSurvivalRules& Rules)
	{
		if (!Test.TestTrue(TEXT("The year produced season reports"), Result.Seasons.Num() >= 4))
		{
			return;
		}
		for (const DAWorldYear::FSeasonReport& Season : Result.Seasons)
		{
			const FString When = FString::Printf(TEXT("season ending day %d"), Season.Day);
			Test.TestEqual(*FString::Printf(TEXT("No settlement dies out (%s)"), *When), Season.RegionsEmpty, 0);
			const double StarvingShare = Season.Alive > 0 ? static_cast<double>(Season.Starving) / Season.Alive : 1.0;
			Test.TestTrue(*FString::Printf(TEXT("At most %.0f%% of the living are starving (%s: %d of %d)"),
				Rules.MaxStarvingShare * 100.0, *When, Season.Starving, Season.Alive), StarvingShare <= Rules.MaxStarvingShare);
			Test.TestTrue(*FString::Printf(TEXT("People eat at least %.1f meals a day (%s: %.2f)"),
				Rules.MinMealsPerNpcDay, *When, Season.MealsPerNpcDay()), Season.MealsPerNpcDay() >= Rules.MinMealsPerNpcDay);
			Test.TestTrue(*FString::Printf(TEXT("Smiths still make tools (%s: %lld made)"), *When, Season.ToolsMade), Season.ToolsMade > 0);
			Test.TestTrue(*FString::Printf(TEXT("Grain is still stored somewhere (%s: %lld)"), *When, Season.GrainHeld), Season.GrainHeld > 0);
		}
		const DAWorldYear::FSeasonReport& Last = Result.Seasons.Last();
		Test.TestTrue(*FString::Printf(TEXT("At least %.0f%% of the founders are alive after a year (%d of %d)"),
			Rules.MinAliveShare * 100.0, Last.Alive, Result.Founded), Last.Alive >= Rules.MinAliveShare * Result.Founded);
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
	// The Sundered Reach as Scripts/editor/place_settlements.py founds it today, with no players and NPC trading on.
	TArray<DAWorldYear::FSite> Sites;
	if (!DAWorldYearTests::LoadSitesOrFail(*this, Sites))
	{
		return false;
	}
	const DAWorldYear::FYearResult Result = DAWorldYear::RunYear(DAWorldYear::FConfig(), Sites);
	AddInfo(Result.Describe());
	DAWorldYearTests::CheckConservation(*this, Result);
	DAWorldYearTests::CheckSurvival(*this, Result, DAWorldYearTests::FSurvivalRules());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldYearFarmedTest, "DA.Simulation.WorldYear.FarmedWorldSurvivesAYear", DALivelihoodTests::Flags)
bool FDAWorldYearFarmedTest::RunTest(const FString& Parameters)
{
	// The same world with farmers, village fields and household hens in every settlement: can the farm tuning alone
	// carry people through a winter?
	TArray<DAWorldYear::FSite> Sites;
	if (!DAWorldYearTests::LoadSitesOrFail(*this, Sites))
	{
		return false;
	}
	DAWorldYear::FConfig Config;
	Config.bFarmLayout = true;
	const DAWorldYear::FYearResult Result = DAWorldYear::RunYear(Config, Sites);
	AddInfo(Result.Describe());
	DAWorldYearTests::CheckConservation(*this, Result);
	DAWorldYearTests::CheckSurvival(*this, Result, DAWorldYearTests::FSurvivalRules());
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
	Config.bFarmLayout = true;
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
			&& A.ToolsMade == B.ToolsMade && A.FoodHeld == B.FoodHeld && A.GrainHeld == B.GrainHeld && A.UnitsTraded == B.UnitsTraded;
	}
	TestTrue(TEXT("And report the same seasons"), bSameSeasons);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldYearStepTest, "DA.Simulation.WorldYear.CoarseStepMatchesServerStep", DALivelihoodTests::Flags)
bool FDAWorldYearStepTest::RunTest(const FString& Parameters)
{
	// The year runs on 5-minute steps; the server runs 1-minute steps. Over a month of a few farmed settlements the two
	// must tell the same story, or the year test would be measuring its own step size.
	TArray<DAWorldYear::FSite> Sites;
	if (!DAWorldYearTests::LoadSitesOrFail(*this, Sites))
	{
		return false;
	}
	DAWorldYear::FConfig Config;
	Config.bFarmLayout = true;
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
		TestTrue(*FString::Printf(TEXT("Report %d: starving within 5%% of the founders (%d vs %d)"), Index, C.Starving, F.Starving),
			FMath::Abs(C.Starving - F.Starving) <= FMath::Max(1, Coarse.Founded / 20));
		TestTrue(*FString::Printf(TEXT("Report %d: meals per NPC per day within 15%% (%.2f vs %.2f)"), Index, C.MealsPerNpcDay(), F.MealsPerNpcDay()),
			FMath::Abs(C.MealsPerNpcDay() - F.MealsPerNpcDay()) <= 0.15 * FMath::Max(0.5, F.MealsPerNpcDay()));
	}
	DAWorldYearTests::CheckConservation(*this, Coarse);
	DAWorldYearTests::CheckConservation(*this, Fine);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
