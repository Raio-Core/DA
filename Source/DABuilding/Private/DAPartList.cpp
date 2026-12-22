// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPartList.h"

uint32 FDAPartList::Pack(const FDAStructurePart& Part)
{
	static_assert(static_cast<int32>(EDAPartKind::Count) <= 16 && static_cast<int32>(EDAPartMaterial::Count) <= 4, "Packed pieces have no room for more kinds or materials.");
	return static_cast<uint32>(Part.Kind) | static_cast<uint32>(Part.Material) << 4 | static_cast<uint32>(Part.Turn & 3) << 6
		| static_cast<uint32>(static_cast<uint8>(Part.X)) << 8 | static_cast<uint32>(static_cast<uint8>(Part.Y)) << 16
		| static_cast<uint32>(static_cast<uint8>(Part.Z)) << 24;
}

bool FDAPartList::Unpack(uint32 Packed, FDAStructurePart& OutPart)
{
	const uint32 Kind = Packed & 15u;
	const uint32 Material = Packed >> 4 & 3u;
	if (Kind >= static_cast<uint32>(EDAPartKind::Count) || Material >= static_cast<uint32>(EDAPartMaterial::Count))
	{
		return false;
	}
	OutPart = FDAStructurePart();
	OutPart.Kind = static_cast<EDAPartKind>(Kind);
	OutPart.Material = static_cast<EDAPartMaterial>(Material);
	OutPart.Turn = static_cast<uint8>(Packed >> 6 & 3u);
	OutPart.X = static_cast<int8>(static_cast<uint8>(Packed >> 8 & 255u));
	OutPart.Y = static_cast<int8>(static_cast<uint8>(Packed >> 16 & 255u));
	OutPart.Z = static_cast<int8>(static_cast<uint8>(Packed >> 24 & 255u));
	return true;
}

void FDAPartList::Pack(TArray<FDAStructurePart>& InOutParts, TArray<FDAPartChunk>& OutChunks)
{
	InOutParts.StableSort([](const FDAStructurePart& A, const FDAStructurePart& B) { return A.BuildOrder < B.BuildOrder; });
	OutChunks.Reset();
	for (int32 Index = 0; Index < InOutParts.Num(); ++Index)
	{
		if (Index % PiecesPerChunk == 0)
		{
			OutChunks.AddDefaulted();
			OutChunks.Last().Pieces.Reserve(FMath::Min(PiecesPerChunk, InOutParts.Num() - Index));
		}
		OutChunks.Last().Pieces.Add(Pack(InOutParts[Index]));
	}
}

void FDAPartList::Unpack(const TArray<FDAPartChunk>& Chunks, TArray<FDAStructurePart>& OutParts)
{
	OutParts.Reset();
	for (const FDAPartChunk& Chunk : Chunks)
	{
		for (const uint32 Packed : Chunk.Pieces)
		{
			FDAStructurePart Part;
			if (!Unpack(Packed, Part))
			{
				OutParts.Reset();
				return;
			}
			OutParts.Add(Part);
		}
	}
}
