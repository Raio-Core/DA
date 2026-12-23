// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DANpcBodyErrands.h"

FDANpcRegionPlaces FDANpcRegionPlaces::AroundHome(const FVector& Home, float Radius)
{
	FDANpcRegionPlaces Places;
	Places.WorkCentre = Places.MarketCentre = Places.WanderCentre = Home;
	Places.WorkRadius = Places.MarketRadius = Places.WanderRadius = FMath::Max(0.f, Radius);
	return Places; // No tavern, chapel or green out here: GetGathering falls back to the market, which is home.
}

bool FDANpcRegionPlaces::GetGathering(EDANpcBodyErrand Errand, FVector& OutCentre, float& OutRadius) const
{
	switch (Errand)
	{
	case EDANpcBodyErrand::Market:
		OutCentre = MarketCentre;
		OutRadius = MarketRadius;
		return true;
	case EDANpcBodyErrand::Tavern:
		OutCentre = TavernCentre;
		OutRadius = TavernRadius;
		break;
	case EDANpcBodyErrand::Pray:
		OutCentre = PrayerCentre;
		OutRadius = PrayerRadius;
		break;
	case EDANpcBodyErrand::Festival:
		OutCentre = FestivalCentre;
		OutRadius = FestivalRadius;
		break;
	default:
		return false;
	}
	if (OutRadius <= 0.f)
	{
		OutCentre = MarketCentre;
		OutRadius = MarketRadius;
	}
	return true;
}

EDANpcBodyErrand FDANpcBodyErrands::Choose(EDANpcAction Action, bool bVisitingMarket)
{
	switch (Action)
	{
	case EDANpcAction::Resting:
		return EDANpcBodyErrand::Home;
	case EDANpcAction::Working:
		return EDANpcBodyErrand::Work;
	case EDANpcAction::Idle:
	default:
		return bVisitingMarket ? EDANpcBodyErrand::Market : EDANpcBodyErrand::Wander;
	}
}

EDANpcBodyErrand FDANpcBodyErrands::Choose(EDANpcAction Action, EDANpcRoutineActivity Activity, bool bVisitingMarket)
{
	if (Action == EDANpcAction::Idle)
	{
		switch (Activity)
		{
		case EDANpcRoutineActivity::Sleep:
		case EDANpcRoutineActivity::EatAtHome:
			return EDANpcBodyErrand::Home;
		case EDANpcRoutineActivity::EatAtTavern:
		case EDANpcRoutineActivity::Tavern:
			return EDANpcBodyErrand::Tavern;
		case EDANpcRoutineActivity::Pray:
			return EDANpcBodyErrand::Pray;
		case EDANpcRoutineActivity::Festival:
			return EDANpcBodyErrand::Festival;
		default:
			break;
		}
	}
	return Choose(Action, bVisitingMarket);
}

FVector FDANpcBodyErrands::PointInDisc(const FVector& Centre, float Radius, uint64 Seed, uint64 Salt)
{
	// SplitMix64 over seed and salt: stable across machines and builds, unlike FRandomStream's int32 seed.
	uint64 State = Seed ^ (Salt * 0xD1B54A32D192ED03ull);
	auto Next = [&State]()
	{
		State += 0x9E3779B97F4A7C15ull;
		uint64 Z = State;
		Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
		Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
		return Z ^ (Z >> 31);
	};
	const double Angle = (static_cast<double>(Next() & 0xFFFFFF) / 16777216.0) * UE_DOUBLE_TWO_PI;
	// Square root spreads points evenly over the disc instead of bunching them at the centre.
	const double Distance = FMath::Max(0.f, Radius) * FMath::Sqrt(static_cast<double>(Next() & 0xFFFFFF) / 16777216.0);
	return Centre + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0);
}
