// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DATownPlots.h"

int32 FDATownPlotPlanner::CountNeeded(const FDATownState& Town, int32 FoundedBuildings, float Extra)
{
	if (Town.Latest.People <= 0 || Town.FoundedPeople <= 0 || FoundedBuildings <= 0)
	{
		return 0;
	}
	const double PerPerson = static_cast<double>(FoundedBuildings) / Town.FoundedPeople;
	// The small step back keeps a whole number whole after the averages' rounding.
	return FMath::CeilToInt32(Town.Averages.People * PerPerson * (1.0 + FMath::Max(0.f, Extra)) - 1e-6);
}

TArray<FDATownPlotAction> FDATownPlotPlanner::PlanDay(const FDATownState& Town, int32 FoundedBuildings, const TArray<FDATownPlotView>& Plots, const FDATownPlotRules& Rules)
{
	TArray<FDATownPlotAction> Out;
	if (!Town.bFounded)
	{
		return Out;
	}

	int32 Builders = 0;
	for (const FName& Role : Rules.BuilderRoles)
	{
		Builders += Town.Latest.CountRole(Role);
	}
	const int32 PerSite = FMath::Max(1, Rules.BuildersPerSite);
	const int32 MaxSites = Builders > 0 ? FMath::Max(1, Builders / PerSite) : 0;
	const bool bCanBuild = MaxSites > 0 && Town.Mood != EDATownMood::Failing && Town.Mood != EDATownMood::Empty;

	int32 Standing = 0;
	int32 Sites = 0;
	for (const FDATownPlotView& Plot : Plots)
	{
		Standing += Plot.Stage == EDATownPlotStage::Standing ? 1 : 0;
		Sites += Plot.Stage == EDATownPlotStage::Staked || Plot.Stage == EDATownPlotStage::Building ? 1 : 0;
	}

	// Between these two a town leaves things alone, so moving in and out of thriving does not board up what it just built.
	const int32 BuildUpTo = CountNeeded(Town, FoundedBuildings, Town.Mood == EDATownMood::Thriving ? Rules.ThrivingExtra : 0.f);
	const int32 KeepUpTo = CountNeeded(Town, FoundedBuildings, Rules.ThrivingExtra) + (Town.Latest.People > 0 ? FMath::Max(0, Rules.SpareBuildings) : 0);

	TSet<int32> Touched;
	auto Act = [&Out, &Touched](EDATownPlotStep Step, int32 Plot, float Progress = 0.f)
	{
		FDATownPlotAction& Action = Out.AddDefaulted_GetRef();
		Action.Step = Step;
		Action.Plot = Plot;
		Action.Progress = Progress;
		Touched.Add(Plot);
	};
	auto FindNearest = [&Plots](EDATownPlotStage Stage)
	{
		for (int32 Index = 0; Index < Plots.Num(); ++Index)
		{
			if (!Plots[Index].bProtected && Plots[Index].Stage == Stage)
			{
				return Index;
			}
		}
		return static_cast<int32>(INDEX_NONE);
	};
	auto FindFurthest = [&Plots](EDATownPlotStage Stage)
	{
		for (int32 Index = Plots.Num() - 1; Index >= 0; --Index)
		{
			if (!Plots[Index].bProtected && Plots[Index].Stage == Stage)
			{
				return Index;
			}
		}
		return static_cast<int32>(INDEX_NONE);
	};

	// Too many: give up what is least finished first, then the outermost house. The hall (plot 0) goes last by its place.
	if (Standing + Sites > KeepUpTo)
	{
		if (const int32 Staked = FindFurthest(EDATownPlotStage::Staked); Staked != INDEX_NONE)
		{
			Act(EDATownPlotStep::Unstake, Staked);
		}
		else if (const int32 HalfBuilt = FindFurthest(EDATownPlotStage::Building); HalfBuilt != INDEX_NONE)
		{
			Act(EDATownPlotStep::Abandon, HalfBuilt);
		}
		else if (const int32 House = FindFurthest(EDATownPlotStage::Standing); House != INDEX_NONE)
		{
			Act(EDATownPlotStep::Abandon, House);
		}
	}
	// Too few: an empty house first, then bare ground, then a ruin's ground.
	else if (bCanBuild && Standing + Sites < BuildUpTo)
	{
		if (const int32 Derelict = FindNearest(EDATownPlotStage::Derelict); Derelict != INDEX_NONE)
		{
			if (Plots[Derelict].Progress >= 1.f || Sites < MaxSites)
			{
				Act(EDATownPlotStep::Reoccupy, Derelict);
			}
		}
		else if (Sites < MaxSites)
		{
			if (const int32 Free = FindNearest(EDATownPlotStage::Free); Free != INDEX_NONE)
			{
				Act(EDATownPlotStep::Stake, Free);
			}
			else if (const int32 Ruin = FindNearest(EDATownPlotStage::Ruined); Ruin != INDEX_NONE)
			{
				Act(EDATownPlotStep::Clear, Ruin);
			}
		}
	}

	// Crews work the sites from the heart outwards. Fewer hands than a full crew are slower in proportion.
	int32 Crews = bCanBuild ? MaxSites : 0;
	const float PerDay = FMath::Min(1.f, static_cast<float>(Builders) / PerSite) / FMath::Max(0.1f, Rules.BuildDays);
	for (int32 Index = 0; Index < Plots.Num(); ++Index)
	{
		const FDATownPlotView& Plot = Plots[Index];
		if (Plot.bProtected || Touched.Contains(Index))
		{
			continue;
		}
		if ((Plot.Stage == EDATownPlotStage::Staked || Plot.Stage == EDATownPlotStage::Building) && Crews > 0)
		{
			--Crews;
			// Quarter-days added up should finish on the last day, not a hair short of it.
			const float Next = Plot.Progress + PerDay;
			Act(EDATownPlotStep::Build, Index, Next >= 0.999f ? 1.f : Next);
		}
		else if (Plot.Stage == EDATownPlotStage::Derelict && Plot.DaysInStage >= Rules.RuinAfterDays)
		{
			Act(EDATownPlotStep::Collapse, Index);
		}
	}
	return Out;
}
