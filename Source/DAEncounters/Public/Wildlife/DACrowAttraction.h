// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * A place that draws crows: a starving, plague-struck or battle-scarred settlement. Fed to UDAAmbientWildlifeSubsystem by
 * whoever knows (village health in DALivelihoods), so this module never depends on the simulation. Cosmetic, client side.
 */
struct DAENCOUNTERS_API FDACrowAttractor
{
	FDACrowAttractor() = default;
	FDACrowAttractor(const FVector& InLocation, float InRadius, float InWeight)
		: Location(InLocation), Radius(InRadius), Weight(InWeight)
	{
	}

	FVector Location = FVector::ZeroVector;
	/** Flocks drawn here land within this radius of Location. */
	float Radius = 3000.f;
	/** 0 to 1: how strongly it draws crows. */
	float Weight = 0.f;
};

/** How attractors bend the ambient birds. */
struct DAENCOUNTERS_API FDACrowRules
{
	/** Share of the normal bird count far from any attractor. Below 1 makes calm country quieter than a dying parish. */
	float CalmDensity = 0.5f;
	/** Share of the normal bird count right at a full-weight attractor. */
	float PeakDensity = 1.5f;
	/** An attractor is felt within this distance of the player (beyond its own radius). */
	float RangeCm = 15000.f;
	/** Chance, at a full-weight attractor in range, that a new flock goes there rather than anywhere around the player. */
	float DrawChance = 0.85f;
};

/** The pure rules: how many birds, and where the next flock lands. */
struct DAENCOUNTERS_API FDACrowAttraction
{
	/** 0 to 1: how strongly attractors are felt at Player (the strongest one, fading to 0 at RangeCm past its radius). */
	static float StrengthAt(const TArray<FDACrowAttractor>& Attractors, const FVector& Player, const FDACrowRules& Rules);

	/** Multiplier on the normal bird count at Player: CalmDensity with nothing near, rising to PeakDensity. */
	static float DensityAt(const TArray<FDACrowAttractor>& Attractors, const FVector& Player, const FDACrowRules& Rules);

	/**
	 * Picks where the next flock lands. Rolls are 0 to 1. With an attractor in range, by DrawChance times its strength the
	 * flock goes to a point inside that attractor (chosen by strength), pulled in to at most MaxDistance from the player so
	 * it is not removed at once; otherwise it lands at a random point SpawnMin to SpawnMax from the player, as before.
	 * Returns true when an attractor was chosen.
	 */
	static bool PickFlockCentre(const TArray<FDACrowAttractor>& Attractors, const FVector& Player, const FDACrowRules& Rules,
		float SpawnMin, float SpawnMax, float MaxDistance, float RollDraw, float RollPick, float RollAngle, float RollDistance, FVector& OutCentre);
};
