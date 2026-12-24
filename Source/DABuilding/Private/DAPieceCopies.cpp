// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPieceCopies.h"

void FDAPieceCopies::Add(uint32 Piece, int32 Mesh, int32 Count)
{
	if (PieceOf.Num() <= Mesh)
	{
		PieceOf.SetNum(Mesh + 1);
	}
	TArray<FCopy>& Copies = ByPiece.FindOrAdd(Piece);
	for (int32 Added = 0; Added < Count; ++Added)
	{
		FCopy& Copy = Copies.AddDefaulted_GetRef();
		Copy.Mesh = Mesh;
		Copy.Number = PieceOf[Mesh].Add(Piece);
	}
}

void FDAPieceCopies::Remove(uint32 Piece, TFunctionRef<void(int32, int32, int32)> TakeOut)
{
	TArray<FCopy>* Copies = ByPiece.Find(Piece);
	while (Copies && Copies->Num() > 0)
	{
		const FCopy Copy = Copies->Pop();
		TArray<uint32>& Pieces = PieceOf[Copy.Mesh];
		const int32 Last = Pieces.Num() - 1;
		TakeOut(Copy.Mesh, Copy.Number, Last);
		if (Copy.Number != Last)
		{
			// The last copy moves into the gap. It may belong to this same piece.
			const uint32 Mover = Pieces[Last];
			Pieces[Copy.Number] = Mover;
			for (FCopy& Moved : ByPiece.FindChecked(Mover))
			{
				if (Moved.Mesh == Copy.Mesh && Moved.Number == Last)
				{
					Moved.Number = Copy.Number;
					break;
				}
			}
		}
		Pieces.Pop();
	}
	ByPiece.Remove(Piece);
}

void FDAPieceCopies::Reset()
{
	ByPiece.Reset();
	PieceOf.Reset();
}
