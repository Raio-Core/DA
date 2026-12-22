// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DABuildAim.h"
#include "DAPartList.h"
#include "DAPartShape.h"

namespace DABuildAimPrivate
{
	/** Cm between the points tried along the look. */
	constexpr double Step = 25.0;

	/** Floors are a little above their storey's height, and the ground is never quite flat. */
	constexpr double StoreySlack = 20.0;

	int8 ToCell(int32 Value)
	{
		return static_cast<int8>(FMath::Clamp(Value, -127, 127));
	}
}

FDAStructurePart FDABuildAim::GetPartAt(const FVector& At, EDAPartKind Kind, EDAPartMaterial Material, int32 Turns, const FDAPartRules& Rules)
{
	using namespace DABuildAimPrivate;
	const int32 X = FMath::RoundToInt32(At.X / Rules.CellSize);
	const int32 Y = FMath::RoundToInt32(At.Y / Rules.CellSize);
	// Things that lie flat go to the nearest level, so looking at the top of a wall puts a floor or roof on it.
	const bool bFlat = Kind == EDAPartKind::Floor || Kind == EDAPartKind::Roof;
	const int32 Z = Kind == EDAPartKind::Foundation ? 0
		: bFlat ? FMath::RoundToInt32(At.Z / Rules.StoreyHeight) : FMath::FloorToInt32((At.Z + StoreySlack) / Rules.StoreyHeight);

	FDAStructurePart Part;
	Part.Kind = Kind;
	Part.Material = Material;
	Part.Turn = static_cast<uint8>(Turns & 3);
	Part.X = ToCell(X);
	Part.Y = ToCell(Y);
	Part.Z = ToCell(FMath::Max(Z, 0));
	if (FDAStructureParts::IsEdgeKind(Kind))
	{
		const double OffX = At.X - X * static_cast<double>(Rules.CellSize);
		const double OffY = At.Y - Y * static_cast<double>(Rules.CellSize);
		const bool bAlongX = FMath::Abs(OffX) >= FMath::Abs(OffY);
		Part.Turn = bAlongX ? (OffX >= 0.0 ? 0 : 2) : (OffY >= 0.0 ? 1 : 3);
		if (Turns & 1)
		{
			// The same edge seen from the cell on the other side, so the piece faces the other way.
			Part.X = ToCell(X + (Part.Turn == 0 ? 1 : (Part.Turn == 2 ? -1 : 0)));
			Part.Y = ToCell(Y + (Part.Turn == 1 ? 1 : (Part.Turn == 3 ? -1 : 0)));
			Part.Turn = static_cast<uint8>((Part.Turn + 2) & 3);
		}
	}
	return Part;
}

EDAPartProblem FDABuildAim::Pick(const FVector& Start, const FVector& End, double MaxBack, EDAPartKind Kind, EDAPartMaterial Material, int32 Turns,
	const TArray<FDAStructurePart>& Parts, const FVector2D& PlotHalfExtent, const FDAPartRules& Rules, FDAStructurePart& OutPart)
{
	const double Length = FVector::Dist(Start, End);
	const FVector Back = Length > 1.0 ? (Start - End) / Length : FVector::ZeroVector;
	const double Furthest = FMath::Min(Length, MaxBack);

	OutPart = GetPartAt(End, Kind, Material, Turns, Rules);
	const EDAPartProblem AtEnd = FDAStructureParts::CheckAdd(Parts, OutPart, PlotHalfExtent, Rules);
	if (AtEnd == EDAPartProblem::None)
	{
		return AtEnd;
	}
	TSet<uint32> Tried = { FDAPartList::Pack(OutPart) };
	for (double Distance = DABuildAimPrivate::Step; Distance <= Furthest; Distance += DABuildAimPrivate::Step)
	{
		const FDAStructurePart Part = GetPartAt(End + Back * Distance, Kind, Material, Turns, Rules);
		bool bKnown = false;
		Tried.Add(FDAPartList::Pack(Part), &bKnown);
		if (!bKnown && FDAStructureParts::CheckAdd(Parts, Part, PlotHalfExtent, Rules) == EDAPartProblem::None)
		{
			OutPart = Part;
			return EDAPartProblem::None;
		}
	}
	return AtEnd;
}

int32 FDABuildAim::FindPiece(const FVector& At, const TArray<FDAStructurePart>& Parts, const FDAPartRules& Rules, double MaxDistance)
{
	int32 Best = INDEX_NONE;
	double BestDistance = MaxDistance;
	TArray<FDAShapeBox> Boxes;
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		const FTransform Place = FDAPartShape::GetPlace(Parts[Index], Rules);
		Boxes.Reset();
		FDAPartShape::AddBoxes(Parts[Index], Rules, Boxes);
		for (const FDAShapeBox& Box : Boxes)
		{
			const FVector InBox = (FTransform(Box.Rotation, Box.Middle) * Place).InverseTransformPosition(At);
			const FVector Half = Box.Size * 0.5;
			const FVector Outside(FMath::Max(FMath::Abs(InBox.X) - Half.X, 0.0), FMath::Max(FMath::Abs(InBox.Y) - Half.Y, 0.0), FMath::Max(FMath::Abs(InBox.Z) - Half.Z, 0.0));
			if (const double Distance = Outside.Size(); Distance < BestDistance)
			{
				BestDistance = Distance;
				Best = Index;
			}
		}
	}
	return Best;
}
