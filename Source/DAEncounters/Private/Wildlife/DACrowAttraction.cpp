// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Wildlife/DACrowAttraction.h"

namespace DACrowAttractionPrivate
{
	float StrengthOf(const FDACrowAttractor& Attractor, const FVector& Player, const FDACrowRules& Rules)
	{
		if (Attractor.Weight <= 0.f)
		{
			return 0.f;
		}
		const float Range = FMath::Max(1.f, Rules.RangeCm);
		const float Past = FMath::Max(0.f, static_cast<float>(FVector::Dist2D(Attractor.Location, Player)) - FMath::Max(0.f, Attractor.Radius));
		const float Falloff = FMath::Clamp(1.f - Past / Range, 0.f, 1.f);
		return FMath::Clamp(Attractor.Weight, 0.f, 1.f) * Falloff;
	}

	FVector DirectionAt(float Angle01)
	{
		const float Angle = Angle01 * 2.f * PI;
		return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
	}
}

float FDACrowAttraction::StrengthAt(const TArray<FDACrowAttractor>& Attractors, const FVector& Player, const FDACrowRules& Rules)
{
	float Best = 0.f;
	for (const FDACrowAttractor& Attractor : Attractors)
	{
		Best = FMath::Max(Best, DACrowAttractionPrivate::StrengthOf(Attractor, Player, Rules));
	}
	return Best;
}

float FDACrowAttraction::DensityAt(const TArray<FDACrowAttractor>& Attractors, const FVector& Player, const FDACrowRules& Rules)
{
	return FMath::Max(0.f, FMath::Lerp(Rules.CalmDensity, Rules.PeakDensity, StrengthAt(Attractors, Player, Rules)));
}

bool FDACrowAttraction::PickFlockCentre(const TArray<FDACrowAttractor>& Attractors, const FVector& Player, const FDACrowRules& Rules,
	float SpawnMin, float SpawnMax, float MaxDistance, float RollDraw, float RollPick, float RollAngle, float RollDistance, FVector& OutCentre)
{
	using DACrowAttractionPrivate::StrengthOf;
	float Total = 0.f;
	float Strongest = 0.f;
	for (const FDACrowAttractor& Attractor : Attractors)
	{
		const float Strength = StrengthOf(Attractor, Player, Rules);
		Total += Strength;
		Strongest = FMath::Max(Strongest, Strength);
	}

	if (Total > 0.f && RollDraw < FMath::Clamp(Rules.DrawChance, 0.f, 1.f) * Strongest)
	{
		// Choose by strength: a dying town draws more flocks than a merely hungry one.
		float Cursor = FMath::Clamp(RollPick, 0.f, 0.9999f) * Total;
		const FDACrowAttractor* Chosen = nullptr;
		for (const FDACrowAttractor& Attractor : Attractors)
		{
			const float Strength = StrengthOf(Attractor, Player, Rules);
			if (Strength <= 0.f)
			{
				continue;
			}
			Chosen = &Attractor;
			if (Cursor < Strength)
			{
				break;
			}
			Cursor -= Strength;
		}
		if (Chosen)
		{
			FVector Centre = Chosen->Location + DACrowAttractionPrivate::DirectionAt(RollAngle) * (FMath::Max(0.f, Chosen->Radius) * FMath::Clamp(RollDistance, 0.f, 1.f));
			const FVector Offset = Centre - Player;
			const float Distance2D = static_cast<float>(Offset.Size2D());
			const float Limit = FMath::Max(1.f, MaxDistance);
			if (Distance2D > Limit)
			{
				Centre = Player + Offset.GetSafeNormal2D() * Limit;
				Centre.Z = Chosen->Location.Z;
			}
			OutCentre = Centre;
			return true;
		}
	}

	const float Low = FMath::Max(0.f, SpawnMin);
	const float Distance = FMath::Lerp(Low, FMath::Max(Low, SpawnMax), FMath::Clamp(RollDistance, 0.f, 1.f));
	OutCentre = Player + DACrowAttractionPrivate::DirectionAt(RollAngle) * Distance;
	return false;
}
