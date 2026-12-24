// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureParts.h"

/**
 * Turns where a player looks into a piece. Pure, in the structure's own space. Only a proposal: the server checks the piece it
 * is sent, never how it was aimed.
 */
struct DABUILDING_API FDABuildAim
{
	/**
	 * The place for a piece at a point. Walls and their like go to the nearest edge of the cell, and Turns (quarter turns)
	 * decides which way they face; everything else is turned by Turns.
	 */
	static FDAStructurePart GetPartAt(const FVector& At, EDAPartKind Kind, EDAPartMaterial Material, int32 Turns, const FDAPartRules& Rules);

	/**
	 * Walks back along the look, from End towards Start, at most MaxBack cm. Gives the first place the piece could stand, which
	 * is what makes pieces snap to their neighbours, or else the place at End and what is wrong with it.
	 */
	static EDAPartProblem Pick(const FVector& Start, const FVector& End, double MaxBack, EDAPartKind Kind, EDAPartMaterial Material, int32 Turns,
		const TArray<FDAStructurePart>& Parts, const FVector2D& PlotHalfExtent, const FDAPartRules& Rules, FDAStructurePart& OutPart);

	/** The piece whose boxes are nearest to a point, no further than MaxDistance. INDEX_NONE if there is none. */
	static int32 FindPiece(const FVector& At, const TArray<FDAStructurePart>& Parts, const FDAPartRules& Rules, double MaxDistance = 10.0);
};
