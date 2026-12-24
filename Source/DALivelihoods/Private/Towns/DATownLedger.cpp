// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DATownLedger.h"

FDATownState* FDATownLedger::FindMutable(FName TownRegion)
{
	return Towns.FindByPredicate([TownRegion](const FDATownState& Town) { return Town.Region == TownRegion; });
}

const FDATownState* FDATownLedger::Find(FName TownRegion) const
{
	return Towns.FindByPredicate([TownRegion](const FDATownState& Town) { return Town.Region == TownRegion; });
}

void FDATownLedger::Sort()
{
	Towns.Sort([](const FDATownState& A, const FDATownState& B) { return A.Region.LexicalLess(B.Region); });
}

bool FDATownLedger::Register(FName TownRegion, FName FactionId, const FDATownLand& Land)
{
	if (TownRegion.IsNone())
	{
		return false;
	}
	FDATownState* Town = FindMutable(TownRegion);
	if (!Town)
	{
		Town = &Towns.AddDefaulted_GetRef();
		Town->Region = TownRegion;
	}
	Town->FactionId = FactionId;
	Town->Land = Land;
	Sort();
	return true;
}

bool FDATownLedger::MarkFounded(FName TownRegion, int32 People)
{
	FDATownState* Town = FindMutable(TownRegion);
	if (!Town || People <= 0)
	{
		return false;
	}
	FDATownState Fresh;
	Fresh.Region = Town->Region;
	Fresh.FactionId = Town->FactionId;
	Fresh.Land = Town->Land;
	// Left in the shed by whoever lived here before.
	Fresh.Store = Town->Store;
	// Kept so the day's count is not taken twice and old deaths are not counted against the new town.
	Fresh.LastCountDay = Town->LastCountDay;
	Fresh.LastCountSimSeconds = Town->LastCountSimSeconds;
	Fresh.bFounded = true;
	Fresh.FoundedPeople = People;
	*Town = MoveTemp(Fresh);
	return true;
}

bool FDATownLedger::SetStore(FName TownRegion, const TMap<FName, int32>& Store)
{
	FDATownState* Town = FindMutable(TownRegion);
	if (!Town)
	{
		return false;
	}
	TMap<FName, int32> Kept;
	for (const TPair<FName, int32>& Item : Store)
	{
		if (!Item.Key.IsNone() && Item.Value > 0)
		{
			Kept.Add(Item.Key, Item.Value);
		}
	}
	Town->Store = MoveTemp(Kept);
	return true;
}

bool FDATownLedger::IsFounded(FName TownRegion) const
{
	const FDATownState* Town = Find(TownRegion);
	return Town && Town->bFounded;
}

int64 FDATownLedger::CountDayAt(double CalendarSeconds, float CountHour)
{
	return static_cast<int64>(FMath::FloorToDouble((CalendarSeconds - static_cast<double>(CountHour) * 3600.0) / 86400.0));
}

EDATownMood FDATownLedger::Judge(const FDATownCensus& Census, const FDATownAverages& Averages, const FDATownRules& Rules)
{
	if (Census.People <= 0)
	{
		return EDATownMood::Empty;
	}
	if (Averages.StarvingShare > Rules.FailingStarvingShare || Averages.KilledShare > Rules.FailingKilledShare)
	{
		return EDATownMood::Failing;
	}
	if (Averages.FoodDays < Rules.StrainedFoodDays || Averages.StarvingShare > Rules.StrainedStarvingShare || Averages.KilledShare > Rules.StrainedKilledShare)
	{
		return EDATownMood::Strained;
	}
	if (Averages.FoodDays >= Rules.ThrivingFoodDays && Averages.StarvingShare <= Rules.ThrivingMaxStarvingShare)
	{
		return EDATownMood::Thriving;
	}
	return EDATownMood::Steady;
}

bool FDATownLedger::ApplyCount(FName TownRegion, int64 Day, double SimSeconds, const FDATownCensus& Census, const FDATownRules& Rules)
{
	FDATownState* Town = FindMutable(TownRegion);
	// Only the same day is refused, not an earlier one: a world clock set back must not stop the counts.
	if (!Town || Day < 0 || Day == Town->LastCountDay)
	{
		return false;
	}
	Town->LastCountDay = Day;
	Town->LastCountSimSeconds = SimSeconds;
	Town->Latest = Census;

	if (Census.People > 0)
	{
		if (!Town->bFounded)
		{
			Town->bFounded = true;
			// The dead were founders or their neighbours too.
			Town->FoundedPeople = Census.People + FMath::Max(0, Census.Deaths);
		}
		Town->EmptySinceDay = -1;
	}
	else if (Town->bFounded && Town->EmptySinceDay < 0)
	{
		Town->EmptySinceDay = Day;
	}

	// The first days are a plain average of what there is; after AverageDays the oldest fades out.
	Town->DaysCounted = FMath::Min(Town->DaysCounted + 1, MAX_int32 - 1);
	const double Weight = 1.0 / FMath::Clamp(Town->DaysCounted, 1, FMath::Max(1, Rules.AverageDays));
	auto Blend = [Weight](double& Average, double Today) { Average += (Today - Average) * Weight; };
	Blend(Town->Averages.People, Census.People);
	Blend(Town->Averages.FoodDays, Census.FoodDays());
	Blend(Town->Averages.StarvingShare, Census.StarvingShare());
	Blend(Town->Averages.IdleShare, Census.People > 0 ? static_cast<double>(Census.Idle) / Census.People : 0.0);
	// Against everyone who was here since the last count, so a massacre reads as a share and never as more than all.
	const int32 Before = Census.People + FMath::Max(0, Census.Deaths);
	Blend(Town->Averages.KilledShare, Before > 0 ? static_cast<double>(FMath::Clamp(Census.Killed, 0, Before)) / Before : 0.0);

	Town->Mood = Judge(Census, Town->Averages, Rules);
	return true;
}

void FDATownLedger::RestoreSaved(TArray<FDATownState>&& Saved)
{
	for (FDATownState& Loaded : Saved)
	{
		if (FDATownState* Known = FindMutable(Loaded.Region))
		{
			Loaded.Land = Known->Land;
			Loaded.FactionId = Known->FactionId;
			*Known = MoveTemp(Loaded);
		}
		else
		{
			Towns.Add(MoveTemp(Loaded));
		}
	}
	Sort();
}
