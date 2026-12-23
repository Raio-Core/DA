// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureTypes.h"
#include "DAPartList.generated.h"

/** Up to 512 packed pieces. Split up because one replicated array may hold at most 2,048 entries. */
USTRUCT()
struct DABUILDING_API FDAPartChunk
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<uint32> Pieces;
};

/**
 * The piece list as clients get it: four bytes a piece, in the order the pieces go up. Health and build order numbers stay
 * on the server.
 */
struct DABUILDING_API FDAPartList
{
	static constexpr int32 PiecesPerChunk = 512;

	/** Most pieces one structure may have. A list is sent whole, and the engine drops a player sent more than 64 KB at once. */
	static constexpr int32 MaxPieces = 8000;

	static uint32 Pack(const FDAStructurePart& Part);
	/** False if the kind or material is unknown. */
	static bool Unpack(uint32 Packed, FDAStructurePart& OutPart);

	/** Sorts by BuildOrder, keeping the given order where it is equal, and packs. */
	static void Pack(TArray<FDAStructurePart>& InOutParts, TArray<FDAPartChunk>& OutChunks);
	/** Empty if anything in it is unknown. */
	static void Unpack(const TArray<FDAPartChunk>& Chunks, TArray<FDAStructurePart>& OutParts);
};
