// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DABuildTypes.h"

class UWorld;

/**
 * Checks against the world itself: ground, water, trees, people, existing houses. The server decides with these; clients run
 * the same ones for the preview, where they may miss things that are not on that machine.
 */
struct DABUILDING_API FDABuildLand
{
	/** Height of the ground under or over a point, whatever stands on it. False if there is none within reach. */
	static bool FindGround(const UWorld& World, const FVector& Near, double& OutZ);

	/** Ground, slope, water, zone, guild land and what is near. Not other structures: the building record knows those. */
	static EDABuildResult CheckPlot(const UWorld& World, const FTransform& Plot, const FDAPlotKind& Kind, const FDAPlayerBuildRules& Rules);

	/** Ground under a new piece, and anything solid in its place. Parts are the ones already there. */
	static EDABuildResult CheckPiece(const UWorld& World, const FTransform& Structure, const FDAStructurePart& NewPart, const TArray<FDAStructurePart>& Parts,
		const FDAPartRules& PartRules, const FDAPlayerBuildRules& Rules);

	/** Middle of a piece in the world, for measuring reach. */
	static FVector GetMiddle(const FTransform& Structure, const FDAStructurePart& Part, const FDAPartRules& PartRules);
};
