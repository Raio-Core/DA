// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DANpcBodyErrands.h"

namespace DANpcBodyErrandsPrivate
{
	/** 0..1, never 1. SplitMix64: stable across machines and builds, unlike FRandomStream's int32 seed. */
	double NextFraction(uint64& State)
	{
		State += 0x9E3779B97F4A7C15ull;
		uint64 Z = State;
		Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
		Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
		return static_cast<double>((Z ^ (Z >> 31)) & 0xFFFFFF) / 16777216.0;
	}

	uint64 MakeState(uint64 Seed, uint64 Salt)
	{
		return Seed ^ (Salt * 0xD1B54A32D192ED03ull);
	}
}

FDANpcRegionPlaces FDANpcRegionPlaces::AroundHome(const FVector& Home, float Radius)
{
	FDANpcRegionPlaces Places;
	Places.WorkCentre = Places.MarketCentre = Places.WanderCentre = Home;
	Places.WorkRadius = Places.MarketRadius = Places.WanderRadius = FMath::Max(0.f, Radius);
	return Places;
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

FVector FDANpcBodyErrands::PointInDisc(const FVector& Centre, float Radius, uint64 Seed, uint64 Salt)
{
	return PointInRing(Centre, 0.f, Radius, Seed, Salt);
}

FVector FDANpcBodyErrands::PointInRing(const FVector& Centre, float InnerRadius, float OuterRadius, uint64 Seed, uint64 Salt)
{
	using namespace DANpcBodyErrandsPrivate;
	uint64 State = MakeState(Seed, Salt);
	const double A = FMath::Max(0.f, InnerRadius);
	const double B = FMath::Max(0.f, OuterRadius);
	const double Angle = NextFraction(State) * UE_DOUBLE_TWO_PI;
	// Even over the area (hence the square root), instead of bunched towards the centre.
	const double Distance = FMath::Sqrt(FMath::Lerp(FMath::Square(FMath::Min(A, B)), FMath::Square(FMath::Max(A, B)), NextFraction(State)));
	return Centre + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0);
}

EDANpcBodyErrand FDANpcBodyErrands::AnswerCall(EDANpcBodyErrand Usual, const FDANpcGathering& Call, uint64 Seed)
{
	if ((Usual == EDANpcBodyErrand::Work && !Call.bFromWork) || (Usual == EDANpcBodyErrand::Home && !Call.bFromHome))
	{
		return Usual;
	}
	uint64 State = DANpcBodyErrandsPrivate::MakeState(Seed, 3000 + static_cast<uint64>(Call.Serial));
	return DANpcBodyErrandsPrivate::NextFraction(State) < Call.Share ? EDANpcBodyErrand::Gather : Usual;
}
