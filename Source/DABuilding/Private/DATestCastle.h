// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureTypes.h"

/**
 * A made-up castle for measuring how many pieces a server and a client can take: curtain wall with towers and a gatehouse, a
 * keep, halls and a paved yard. Not a design for the game's castles.
 */
struct FDATestCastle
{
	/** Cells from the middle to the outer wall. */
	static constexpr int32 HalfCells = 13;

	/** The first Count pieces, or all of them if there are fewer (about 3,080), less any that nothing would hold up. */
	static void Make(int32 Count, TArray<FDAStructurePart>& OutParts);
};
