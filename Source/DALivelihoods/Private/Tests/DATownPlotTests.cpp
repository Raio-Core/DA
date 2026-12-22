// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Which plots rise, empty and fall: growth of a thriving town, shrinking after deaths, ruin of an empty one.
// Run: Automation RunTests DA.Livelihoods.Towns.Plots

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/DALivelihoodTestCatalog.h"
#include "Towns/DATownPlots.h"

namespace DATownPlotTests
{
	constexpr int32 Founded = 8;

	FDATownState MakeTown(int32 People, EDATownMood Mood, int32 Carpenters = 1, int32 Labourers = 2)
	{
		FDATownState Town;
		Town.bFounded = true;
		Town.FoundedPeople = 10;
		Town.Mood = Mood;
		Town.Latest.People = People;
		Town.Averages.People = People;
		Town.Latest.PeopleByRole.Add(TEXT("Carpenter"), Carpenters);
		Town.Latest.PeopleByRole.Add(TEXT("Labourer"), Labourers);
		return Town;
	}

	TArray<FDATownPlotView> MakePlots(int32 Total)
	{
		TArray<FDATownPlotView> Plots;
		for (int32 Index = 0; Index < Total; ++Index)
		{
			FDATownPlotView& Plot = Plots.AddDefaulted_GetRef();
			Plot.Stage = Index < Founded ? EDATownPlotStage::Standing : EDATownPlotStage::Free;
			Plot.Progress = Index < Founded ? 1.f : 0.f;
		}
		return Plots;
	}

	int32 CountStage(const TArray<FDATownPlotView>& Plots, EDATownPlotStage Stage)
	{
		int32 Count = 0;
		for (const FDATownPlotView& Plot : Plots)
		{
			Count += Plot.Stage == Stage ? 1 : 0;
		}
		return Count;
	}

	/** Runs days the way the structure record would apply them. False if a step does not fit its plot. */
	bool RunDays(const FDATownState& Town, TArray<FDATownPlotView>& Plots, int32 Days, const FDATownPlotRules& Rules)
	{
		for (int32 Day = 0; Day < Days; ++Day)
		{
			for (FDATownPlotView& Plot : Plots)
			{
				Plot.DaysInStage += 1.0;
			}
			TSet<int32> Seen;
			for (const FDATownPlotAction& Action : FDATownPlotPlanner::PlanDay(Town, Founded, Plots, Rules))
			{
				FDATownPlotView& Plot = Plots[Action.Plot];
				const EDATownPlotStage Old = Plot.Stage;
				const bool bSite = Old == EDATownPlotStage::Staked || Old == EDATownPlotStage::Building;
				bool bValid = !Seen.Contains(Action.Plot) && !Plot.bProtected;
				Seen.Add(Action.Plot);
				switch (Action.Step)
				{
				case EDATownPlotStep::Stake:
					bValid &= Old == EDATownPlotStage::Free;
					Plot.Stage = EDATownPlotStage::Staked;
					Plot.Progress = 0.f;
					break;
				case EDATownPlotStep::Build:
					bValid &= bSite && Action.Progress > Plot.Progress;
					Plot.Progress = Action.Progress;
					Plot.Stage = Action.Progress >= 1.f ? EDATownPlotStage::Standing : EDATownPlotStage::Building;
					break;
				case EDATownPlotStep::Unstake:
					bValid &= Old == EDATownPlotStage::Staked;
					Plot.Stage = EDATownPlotStage::Free;
					break;
				case EDATownPlotStep::Abandon:
					bValid &= Old == EDATownPlotStage::Standing || Old == EDATownPlotStage::Building;
					Plot.Stage = EDATownPlotStage::Derelict;
					break;
				case EDATownPlotStep::Reoccupy:
					bValid &= Old == EDATownPlotStage::Derelict;
					Plot.Stage = Plot.Progress >= 1.f ? EDATownPlotStage::Standing : EDATownPlotStage::Building;
					break;
				case EDATownPlotStep::Collapse:
					bValid &= Old == EDATownPlotStage::Derelict;
					Plot.Stage = EDATownPlotStage::Ruined;
					break;
				case EDATownPlotStep::Clear:
					bValid &= Old == EDATownPlotStage::Ruined;
					Plot.Stage = EDATownPlotStage::Free;
					Plot.Progress = 0.f;
					break;
				}
				if (!bValid)
				{
					return false;
				}
				if (Plot.Stage != Old)
				{
					Plot.DaysInStage = 0.0;
				}
			}
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATownPlotGrowthTest, "DA.Livelihoods.Towns.Plots.Growth", DALivelihoodTests::Flags)

bool FDATownPlotGrowthTest::RunTest(const FString& Parameters)
{
	using namespace DATownPlotTests;
	const FDATownPlotRules Rules;
	TArray<FDATownPlotView> Plots = MakePlots(16);
	TestEqual(TEXT("A steady town of its founding size changes nothing"), FDATownPlotPlanner::PlanDay(MakeTown(10, EDATownMood::Steady), Founded, Plots, Rules).Num(), 0);

	const FDATownState Thriving = MakeTown(10, EDATownMood::Thriving);
	TestTrue(TEXT("Day one"), RunDays(Thriving, Plots, 1, Rules));
	TestTrue(TEXT("stakes out the nearest free plot"), Plots[8].Stage == EDATownPlotStage::Staked && CountStage(Plots, EDATownPlotStage::Staked) == 1);
	TestTrue(TEXT("Four more days"), RunDays(Thriving, Plots, 4, Rules));
	TestTrue(TEXT("finish it"), Plots[8].Stage == EDATownPlotStage::Standing);
	TestTrue(TEXT("A long good time"), RunDays(Thriving, Plots, 100, Rules));
	TestEqual(TEXT("stops at half as many again"), CountStage(Plots, EDATownPlotStage::Standing), 12);

	TestTrue(TEXT("Back to steady"), RunDays(MakeTown(10, EDATownMood::Steady), Plots, 50, Rules));
	TestEqual(TEXT("boards up nothing"), CountStage(Plots, EDATownPlotStage::Standing), 12);

	Plots = MakePlots(16);
	RunDays(MakeTown(10, EDATownMood::Thriving, 0, 0), Plots, 20, Rules);
	TestEqual(TEXT("No builders, no buildings"), CountStage(Plots, EDATownPlotStage::Standing), 8);

	// One builder is a third of a crew: 12 days instead of 4.
	RunDays(MakeTown(10, EDATownMood::Thriving, 1, 0), Plots, 12, Rules);
	TestTrue(TEXT("A lone carpenter is still at it"), Plots[8].Stage == EDATownPlotStage::Building);
	RunDays(MakeTown(10, EDATownMood::Thriving, 1, 0), Plots, 1, Rules);
	TestTrue(TEXT("and then done"), Plots[8].Stage == EDATownPlotStage::Standing);

	Plots = MakePlots(8);
	TestTrue(TEXT("No room left is no trouble"), RunDays(Thriving, Plots, 5, Rules) && CountStage(Plots, EDATownPlotStage::Standing) == 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATownPlotDeclineTest, "DA.Livelihoods.Towns.Plots.Decline", DALivelihoodTests::Flags)

bool FDATownPlotDeclineTest::RunTest(const FString& Parameters)
{
	using namespace DATownPlotTests;
	const FDATownPlotRules Rules;
	TArray<FDATownPlotView> Plots = MakePlots(12);

	// Three left of ten: they need 3 houses, keep up to 4 plus one spare.
	const FDATownState Shrunk = MakeTown(3, EDATownMood::Steady);
	TestTrue(TEXT("One day"), RunDays(Shrunk, Plots, 1, Rules));
	TestTrue(TEXT("boards up the outermost house only"), Plots[7].Stage == EDATownPlotStage::Derelict && CountStage(Plots, EDATownPlotStage::Derelict) == 1);
	TestTrue(TEXT("Ten days"), RunDays(Shrunk, Plots, 9, Rules));
	TestEqual(TEXT("and stops"), CountStage(Plots, EDATownPlotStage::Standing), 5);

	TestTrue(TEXT("People come back"), RunDays(MakeTown(10, EDATownMood::Steady), Plots, 5, Rules));
	TestEqual(TEXT("and move into the empty houses"), CountStage(Plots, EDATownPlotStage::Standing), 8);

	TArray<FDATownPlotView> Works = MakePlots(12);
	Works[8].Stage = EDATownPlotStage::Building;
	Works[8].Progress = 0.5f;
	Works[9].Stage = EDATownPlotStage::Staked;
	TestTrue(TEXT("Shrinking mid-build"), RunDays(Shrunk, Works, 2, Rules));
	TestTrue(TEXT("drops the stakes, then the half-built house"),
		Works[9].Stage == EDATownPlotStage::Free && Works[8].Stage == EDATownPlotStage::Derelict && Works[7].Stage == EDATownPlotStage::Standing);

	const FDATownState Dead = MakeTown(0, EDATownMood::Empty, 0, 0);
	Plots[2].bProtected = true;
	TestTrue(TEXT("Everyone gone"), RunDays(Dead, Plots, 7, Rules));
	TestTrue(TEXT("The hall is boarded up last"), Plots[0].Stage == EDATownPlotStage::Derelict && Plots[0].DaysInStage == 0.0);
	TestTrue(TEXT("A month on"), RunDays(Dead, Plots, 30, Rules));
	TestEqual(TEXT("All ruins"), CountStage(Plots, EDATownPlotStage::Ruined), 7);
	TestTrue(TEXT("but the protected house"), Plots[2].Stage == EDATownPlotStage::Standing);

	FDATownState Unfounded = Dead;
	Unfounded.bFounded = false;
	TestEqual(TEXT("A town nobody founded is left alone"), FDATownPlotPlanner::PlanDay(Unfounded, Founded, MakePlots(4), Rules).Num(), 0);

	// Resettled: no free ground beside the ruins, so they are cleared and built on.
	TArray<FDATownPlotView> Ruins = MakePlots(8);
	for (FDATownPlotView& Plot : Ruins)
	{
		Plot.Stage = EDATownPlotStage::Ruined;
	}
	TestTrue(TEXT("Resettled"), RunDays(MakeTown(10, EDATownMood::Steady), Ruins, 60, Rules));
	TestEqual(TEXT("Rebuilt"), CountStage(Ruins, EDATownPlotStage::Standing), 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATownPlotGroundTest, "DA.Livelihoods.Towns.Plots.Ground", DALivelihoodTests::Flags)

bool FDATownPlotGroundTest::RunTest(const FString& Parameters)
{
	using namespace DATownPlotTests;
	const FDATownPlotRules Rules;
	const FName Mill(TEXT("Region_Mill"));
	const FVector Centre(100000.0, -50000.0, 300.0);
	const TArray<FVector2D> Roads = {FVector2D(1.0, 0.0)};
	const TArray<FDATownPlotSite> Sites = FDATownPlotPlanner::PlanSites(Mill, Centre, 4500.f, Roads, Rules);
	const TArray<FDATownPlotSite> Again = FDATownPlotPlanner::PlanSites(Mill, Centre, 4500.f, Roads, Rules);
	TestTrue(TEXT("A town has room to grow"), Sites.Num() >= 12);
	bool bSame = Sites.Num() == Again.Num();
	bool bApart = true;
	bool bOrdered = true;
	int32 NumOnRoad = 0;
	double Last = Rules.OpenMiddle;
	for (int32 Index = 0; Index < Sites.Num(); ++Index)
	{
		const FDATownPlotSite& Site = Sites[Index];
		bSame = bSame && Site.Key == Again[Index].Key && Site.Location == Again[Index].Location;
		const double Distance = (Site.Location - Centre).Size();
		bOrdered &= Distance >= Last && Distance <= 4500.0;
		Last = Distance;
		NumOnRoad += Site.bOnRoad ? 1 : 0;
		for (int32 Other = 0; Other < Index; ++Other)
		{
			bApart &= Site.Key != Sites[Other].Key && (Site.Location - Sites[Other].Location).Size() >= 2.0 * Rules.PlotHalfExtent.Size();
		}
	}
	TestTrue(TEXT("Always the same plots"), bSame);
	TestTrue(TEXT("Nearest first, none in the middle or outside"), bOrdered);
	TestTrue(TEXT("No two plots can touch"), bApart);
	TestTrue(TEXT("Only the plots across the road are marked"), NumOnRoad > 0 && NumOnRoad <= 3);
	return true;
}

#endif
