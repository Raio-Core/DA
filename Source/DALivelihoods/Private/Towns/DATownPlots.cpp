// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DATownPlots.h"
#include "Misc/Crc.h"

TArray<FDATownPlotSite> FDATownPlotPlanner::PlanSites(FName TownRegion, const FVector& Centre, float Radius, const TArray<FVector2D>& RoadsOut, const FDATownPlotRules& Rules)
{
	TArray<FDATownPlotSite> Out;
	const double Spacing = FMath::Max(500.0, static_cast<double>(Rules.PlotSpacing));
	const double Corner = Rules.PlotHalfExtent.Size();
	const int32 Reach = FMath::FloorToInt32(FMath::Max(0.0, static_cast<double>(Radius)) / Spacing);
	for (int32 East = -Reach; East <= Reach; ++East)
	{
		for (int32 North = -Reach; North <= Reach; ++North)
		{
			FDATownPlotSite Site;
			const FString Key = FString::Printf(TEXT("%s_Plot%+d%+d"), *TownRegion.ToString(), East, North);
			Site.Key = FName(*Key);
			// A little out of line, but never by so much that two plots could touch.
			const uint32 Roll = FCrc::StrCrc32(*Key);
			const double Loose = FMath::Max(0.0, FMath::Min(200.0, Spacing * 0.5 - Corner));
			const FVector2D Flat(East * Spacing + ((Roll & 0xFF) / 255.0 - 0.5) * Loose, North * Spacing + (((Roll >> 8) & 0xFF) / 255.0 - 0.5) * Loose);
			const double Distance = Flat.Size();
			if (Distance > Radius || Distance < Rules.OpenMiddle)
			{
				continue;
			}
			Site.Location = Centre + FVector(Flat.X, Flat.Y, 0.0);
			Site.Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Flat.Y, -Flat.X)) + (((Roll >> 16) & 0xFF) / 255.0 - 0.5) * 20.0;
			for (const FVector2D& Road : RoadsOut)
			{
				const FVector2D Along = Road.GetSafeNormal();
				const double Forward = Flat.X * Along.X + Flat.Y * Along.Y;
				const double Aside = FMath::Abs(Flat.X * Along.Y - Flat.Y * Along.X);
				Site.bOnRoad |= Forward > 0.0 && Aside < Rules.RoadHalfWidth + Corner;
			}
			Out.Add(MoveTemp(Site));
		}
	}
	Out.Sort([&Centre](const FDATownPlotSite& A, const FDATownPlotSite& B)
	{
		const double DistA = (A.Location - Centre).SizeSquared();
		const double DistB = (B.Location - Centre).SizeSquared();
		return DistA != DistB ? DistA < DistB : A.Key.LexicalLess(B.Key);
	});
	return Out;
}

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

int32 FDATownPlotPlanner::CountBuilders(const FDATownState& Town, const FDATownPlotRules& Rules)
{
	int32 Builders = 0;
	for (const FName& Role : Rules.BuilderRoles)
	{
		Builders += Town.Latest.CountRole(Role);
	}
	return Builders;
}

TArray<FDATownPlotAction> FDATownPlotPlanner::PlanDay(const FDATownState& Town, int32 FoundedBuildings, const TArray<FDATownPlotView>& Plots, const FDATownPlotRules& Rules)
{
	TArray<FDATownPlotAction> Out;
	if (!Town.bFounded)
	{
		return Out;
	}

	const int32 Builders = CountBuilders(Town, Rules);
	const int32 PerSite = FMath::Max(1, Rules.BuildersPerSite);
	const int32 MaxCrews = Builders > 0 ? FMath::Max(1, Builders / PerSite) : 0;
	const int32 MaxSites = Rules.MaxSites >= 0 ? FMath::Min(MaxCrews, Rules.MaxSites) : MaxCrews;
	const bool bCanBuild = MaxCrews > 0 && Town.Mood != EDATownMood::Failing && Town.Mood != EDATownMood::Empty;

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
