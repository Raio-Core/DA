// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Fishing/DAFishing.h"

#define LOCTEXT_NAMESPACE "DAFishing"

float FDAFishSpecies::GetCommonness(EDAFishingWater Water) const
{
	switch (Water)
	{
	case EDAFishingWater::River: return River;
	case EDAFishingWater::Lake: return Lake;
	case EDAFishingWater::Sea: return Sea;
	}
	return 0.f;
}

const TArray<FDAFishSpecies>& FDAFishingLogic::GetSpecies()
{
	static const TArray<FDAFishSpecies> All = []
	{
		TArray<FDAFishSpecies> Out;
		const auto Add = [&Out](const TCHAR* Id, const FText& Caught, const TCHAR* Item, int32 Min, int32 Max, float River, float Lake, float Sea) -> FDAFishSpecies&
		{
			FDAFishSpecies& Fish = Out.AddDefaulted_GetRef();
			Fish.SpeciesId = FName(Id);
			Fish.Caught = Caught;
			Fish.ItemId = FName(Item);
			Fish.MinCount = Min;
			Fish.MaxCount = Max;
			Fish.River = River;
			Fish.Lake = Lake;
			Fish.Sea = Sea;
			return Fish;
		};
		const auto Good = [](FDAFishSpecies& Fish, int32 Level) { Fish.SkillLevel = Level; Fish.Activity = TEXT("FishGood"); };
		const auto Prize = [](FDAFishSpecies& Fish, int32 Level) { Fish.SkillLevel = Level; Fish.Activity = TEXT("FishPrize"); };

		Add(TEXT("Roach"), LOCTEXT("Roach", "You land a silver roach."), TEXT("Item_RawFish"), 1, 1, 30.f, 30.f, 0.f);
		Add(TEXT("Perch"), LOCTEXT("Perch", "You land a striped perch, all spines."), TEXT("Item_RawFish"), 1, 1, 18.f, 30.f, 0.f);
		Add(TEXT("Trout"), LOCTEXT("Trout", "You land a brown trout."), TEXT("Item_RawFish"), 1, 2, 26.f, 10.f, 0.f).LowSun = 2.f;
		Add(TEXT("Herring"), LOCTEXT("Herring", "A herring on every hook."), TEXT("Item_RawFish"), 2, 3, 0.f, 0.f, 40.f).LowSun = 1.5f;
		Add(TEXT("Cod"), LOCTEXT("Cod", "You haul up a cod, heavy as a boot."), TEXT("Item_RawFish"), 2, 3, 0.f, 0.f, 24.f);
		{
			FDAFishSpecies& Bream = Add(TEXT("Bream"), LOCTEXT("Bream", "You land a bronze bream, broad as a trencher."), TEXT("Item_RawFish"), 2, 3, 8.f, 16.f, 0.f);
			Good(Bream, 20);
			Bream.LowSun = 1.5f;
		}
		{
			FDAFishSpecies& Eel = Add(TEXT("Eel"), LOCTEXT("Eel", "You land a silver eel, and it ties itself round your wrist."), TEXT("Item_SilverEel"), 1, 1, 8.f, 8.f, 3.f);
			Good(Eel, 25);
			Eel.Night = 4.f;
			Eel.Season = EDASeason::Autumn;
			Eel.InSeason = 2.f;
		}
		{
			FDAFishSpecies& Pike = Add(TEXT("Pike"), LOCTEXT("Pike", "You drag in an old pike, scarred by other men's hooks."), TEXT("Item_OldPike"), 1, 1, 3.f, 8.f, 0.f);
			Prize(Pike, 60);
			Pike.Season = EDASeason::Winter;
			Pike.InSeason = 2.f;
		}
		{
			FDAFishSpecies& Salmon = Add(TEXT("Salmon"), LOCTEXT("Salmon", "You land a king salmon, bright from the sea."), TEXT("Item_KingSalmon"), 1, 1, 4.f, 1.f, 4.f);
			Prize(Salmon, 65);
			Salmon.LowSun = 2.f;
			Salmon.Season = EDASeason::Autumn;
			Salmon.InSeason = 4.f;
		}
		return Out;
	}();
	return All;
}

float FDAFishingLogic::Eagerness(const FDAFishingConditions& Conditions)
{
	float Out = 1.f;
	switch (Conditions.Phase)
	{
	case EDADayPhase::Dawn:
	case EDADayPhase::Dusk: Out = 1.5f; break;
	case EDADayPhase::Night: Out = 0.9f; break;
	case EDADayPhase::Day: break;
	}
	if (Conditions.Season == EDASeason::Winter)
	{
		Out *= 0.7f;
	}
	Out *= 1.f + 0.3f * FMath::Clamp(Conditions.Rain, 0.f, 1.f);
	return Out * (1.f - 0.6f * FMath::Clamp(Conditions.Lightning, 0.f, 1.f));
}

float FDAFishingLogic::SecondsToBite(const FDAFishingConditions& Conditions, float ToolSpeed, float Roll)
{
	const float Plain = FMath::Lerp(6.f, 20.f, FMath::Clamp(Roll, 0.f, 1.f));
	return FMath::Clamp(Plain / (Eagerness(Conditions) * FMath::Max(ToolSpeed, 0.1f)), 3.f, 45.f);
}

const FDAFishSpecies* FDAFishingLogic::PickSpecies(EDAFishingWater Water, const FDAFishingConditions& Conditions, float SkillLevel, float Roll)
{
	const bool bLowSun = Conditions.Phase == EDADayPhase::Dawn || Conditions.Phase == EDADayPhase::Dusk;
	const auto Weigh = [&](const FDAFishSpecies& Fish)
	{
		if (SkillLevel < Fish.SkillLevel)
		{
			return 0.f;
		}
		return Fish.GetCommonness(Water) * (bLowSun ? Fish.LowSun : 1.f) * (Conditions.Phase == EDADayPhase::Night ? Fish.Night : 1.f)
			* (Fish.Season.IsSet() && Fish.Season.GetValue() == Conditions.Season ? Fish.InSeason : 1.f);
	};

	float Total = 0.f;
	for (const FDAFishSpecies& Fish : GetSpecies())
	{
		Total += Weigh(Fish);
	}
	float Left = FMath::Clamp(Roll, 0.f, 1.f) * Total;
	const FDAFishSpecies* Last = nullptr;
	for (const FDAFishSpecies& Fish : GetSpecies())
	{
		const float Weight = Weigh(Fish);
		if (Weight <= 0.f)
		{
			continue;
		}
		Last = &Fish;
		if (Left < Weight)
		{
			return Last;
		}
		Left -= Weight;
	}
	return Last;
}

void FDAFishingLogic::Restock(FDAFishStock& Stock, double MaxFish, double HoursPerFish, double NowHours)
{
	const double Hours = NowHours - Stock.AsOfHours;
	Stock.AsOfHours = NowHours;
	if (Hours > 0.0)
	{
		Stock.Fish += Hours / FMath::Max(HoursPerFish, 0.01);
	}
	Stock.Fish = FMath::Clamp(Stock.Fish, 0.0, MaxFish);
}

#undef LOCTEXT_NAMESPACE
