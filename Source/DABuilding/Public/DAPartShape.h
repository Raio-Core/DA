// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureParts.h"
#include "DAStructureShape.h"
#include "DAPartShape.generated.h"

/** How a kit mesh is laid into the space of a piece. */
UENUM()
enum class EDAKitFit : uint8
{
	/** Stretched to fill the piece. */
	Piece,
	/** One copy per box of the piece: a battlement made of a wall mesh. */
	EachBox,
	/** Three copies, one above the other: the kit's stairs climb a third of a storey. */
	ThreeFlights,
};

/**
 * Where a piece stands and what it is made of. Pure, so the server and every client agree on what can be walked on. A piece's
 * own space has +X towards the edge Turn names, Y along that edge, and Z 0 at the bottom of its storey; the origin is on the
 * edge for walls and their like, and in the middle of the cell for everything else.
 */
struct DABUILDING_API FDAPartShape
{
	/** From the piece's own space to the structure's. */
	static FTransform GetPlace(const FDAStructurePart& Part, const FDAPartRules& Rules);

	/** The space the piece fills, in its own space. */
	static FBox GetFrame(const FDAStructurePart& Part, const FDAPartRules& Rules);

	/** The piece as boxes, in its own space: always its collision, and its looks when there is no kit mesh. Adds to OutBoxes. */
	static void AddBoxes(const FDAStructurePart& Part, const FDAPartRules& Rules, TArray<FDAShapeBox>& OutBoxes);

	/**
	 * Lays a kit mesh into the piece, in the piece's own space. The mesh's front (and the low side of a slope) is its +Y,
	 * as in the medieval house kit; its pivot does not matter. Adds to OutTransforms.
	 */
	static void AddMeshes(const FDAStructurePart& Part, const FDAPartRules& Rules, EDAKitFit Fit, const FBox& MeshBounds, TArray<FTransform>& OutTransforms);

	/**
	 * Is this piece there to be seen? Pieces go up in list order with progress. An abandoned or badly damaged building loses
	 * part of its roof, and a ruin keeps its foundations and about half of what stood on the ground.
	 */
	static bool IsShown(const FDAStructurePart& Part, int32 Index, const FDAStructureLooks& Looks);
};
