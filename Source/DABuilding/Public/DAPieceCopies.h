// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Remembers which copies in which instanced meshes belong to which piece, so one piece can be taken out without redrawing the
 * rest. Only the bookkeeping: no components. A piece is named by its packed form (FDAPartList::Pack), which is unique in a
 * structure. Copies are always added at the end of a mesh and removed from its end, so no other copy ever changes its number.
 */
class DABUILDING_API FDAPieceCopies
{
public:
	/** Notes that Count new copies at the end of this mesh belong to Piece. */
	void Add(uint32 Piece, int32 Mesh, int32 Count = 1);

	/**
	 * Forgets a piece. For each of its copies the caller must move copy Last of the mesh to Index (unless they are the same)
	 * and then remove copy Last.
	 */
	void Remove(uint32 Piece, TFunctionRef<void(int32 /*Mesh*/, int32 /*Index*/, int32 /*Last*/)> TakeOut);

	void Reset();

	bool Contains(uint32 Piece) const { return ByPiece.Contains(Piece); }
	int32 NumPieces() const { return ByPiece.Num(); }
	int32 NumCopies(int32 Mesh) const { return PieceOf.IsValidIndex(Mesh) ? PieceOf[Mesh].Num() : 0; }
	void GetPieces(TArray<uint32>& OutPieces) const { ByPiece.GetKeys(OutPieces); }

private:
	struct FCopy
	{
		int32 Mesh = 0;
		int32 Number = 0;
	};

	TMap<uint32, TArray<FCopy>> ByPiece;
	/** By mesh, then by copy. */
	TArray<TArray<uint32>> PieceOf;
};
