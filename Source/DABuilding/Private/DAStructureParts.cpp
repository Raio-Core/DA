// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAStructureParts.h"

namespace DAStructurePartsPrivate
{
	enum class ESlot : uint8
	{
		Base,
		EdgeX,
		EdgeY,
		Middle,
		Roof,
	};

	uint64 MakeSlot(int32 X, int32 Y, int32 Z, ESlot Slot)
	{
		// Offset keeps neighbours of int8 cells positive.
		return (static_cast<uint64>(X + 512) << 40) | (static_cast<uint64>(Y + 512) << 24) | (static_cast<uint64>(Z + 512) << 8)
			| static_cast<uint64>(Slot);
	}

	/** The edge of a cell that Turn names. The -X edge of a cell is the +X edge of its neighbour. */
	uint64 MakeEdgeSlot(int32 X, int32 Y, int32 Z, int32 Turn)
	{
		switch (Turn)
		{
		case 0: return MakeSlot(X, Y, Z, ESlot::EdgeX);
		case 1: return MakeSlot(X, Y, Z, ESlot::EdgeY);
		case 2: return MakeSlot(X - 1, Y, Z, ESlot::EdgeX);
		default: return MakeSlot(X, Y - 1, Z, ESlot::EdgeY);
		}
	}

	void TurnOffset(int32 Turn, int32& OutX, int32& OutY)
	{
		OutX = Turn == 0 ? 1 : (Turn == 2 ? -1 : 0);
		OutY = Turn == 1 ? 1 : (Turn == 3 ? -1 : 0);
	}

	bool Refuse(FString* OutReason, const TCHAR* Reason)
	{
		if (OutReason)
		{
			*OutReason = Reason;
		}
		return false;
	}

	/** Can something on the storey above stand on this? */
	bool CarriesAbove(EDAPartKind Kind)
	{
		return Kind == EDAPartKind::Wall || Kind == EDAPartKind::Window || Kind == EDAPartKind::Doorway || Kind == EDAPartKind::Pillar;
	}
}

int32 FDAPartRules::GetReach(EDAPartMaterial Material) const
{
	switch (Material)
	{
	case EDAPartMaterial::Thatch: return ThatchReach;
	case EDAPartMaterial::Stone: return StoneReach;
	default: return TimberReach;
	}
}

FName FDAPartRules::GetDefaultItem(EDAPartMaterial Material)
{
	switch (Material)
	{
	case EDAPartMaterial::Stone: return TEXT("Item_Stone");
	case EDAPartMaterial::Timber: return TEXT("Item_Plank");
	// No straw item exists yet; a thatched roof costs its rafters.
	default: return TEXT("Item_Log");
	}
}

bool FDAStructureParts::IsEdgeKind(EDAPartKind Kind)
{
	return Kind == EDAPartKind::Wall || Kind == EDAPartKind::Window || Kind == EDAPartKind::Doorway || Kind == EDAPartKind::Fence
		|| Kind == EDAPartKind::Battlement;
}

uint64 FDAStructureParts::GetSlot(const FDAStructurePart& Part)
{
	using namespace DAStructurePartsPrivate;
	if (IsEdgeKind(Part.Kind))
	{
		return MakeEdgeSlot(Part.X, Part.Y, Part.Z, Part.Turn);
	}
	switch (Part.Kind)
	{
	case EDAPartKind::Foundation:
	case EDAPartKind::Floor:
		return MakeSlot(Part.X, Part.Y, Part.Z, ESlot::Base);
	case EDAPartKind::Roof:
		return MakeSlot(Part.X, Part.Y, Part.Z, ESlot::Roof);
	default:
		return MakeSlot(Part.X, Part.Y, Part.Z, ESlot::Middle);
	}
}

EDAPartProblem FDAStructureParts::CheckPlace(const FDAStructurePart& Part, const FVector2D& PlotHalfExtent, const FDAPartRules& Rules)
{
	if (Part.Kind >= EDAPartKind::Count || Part.Material >= EDAPartMaterial::Count || Part.Turn > 3 || Part.Health > 100)
	{
		return EDAPartProblem::BadPiece;
	}
	if (Part.Z < 0 || Part.Z > Rules.MaxStorey || (Part.Kind == EDAPartKind::Foundation && Part.Z != 0))
	{
		return EDAPartProblem::BadStorey;
	}
	// A cell is centred on its number, so it covers half a cell to each side. 1 cm of slack for rounding.
	if ((FMath::Abs(static_cast<double>(Part.X)) + 0.5) * Rules.CellSize > PlotHalfExtent.X + 1.0
		|| (FMath::Abs(static_cast<double>(Part.Y)) + 0.5) * Rules.CellSize > PlotHalfExtent.Y + 1.0)
	{
		return EDAPartProblem::OutsidePlot;
	}
	return EDAPartProblem::None;
}

EDAPartProblem FDAStructureParts::CheckAdd(const TArray<FDAStructurePart>& Parts, const FDAStructurePart& NewPart, const FVector2D& PlotHalfExtent,
	const FDAPartRules& Rules)
{
	if (const EDAPartProblem Problem = CheckPlace(NewPart, PlotHalfExtent, Rules); Problem != EDAPartProblem::None)
	{
		return Problem;
	}
	const uint64 NewSlot = GetSlot(NewPart);
	if (Parts.ContainsByPredicate([NewSlot](const FDAStructurePart& Part) { return GetSlot(Part) == NewSlot; }))
	{
		return EDAPartProblem::Taken;
	}
	TArray<FDAStructurePart> With = Parts;
	With.Add(NewPart);
	TArray<int32> Unsupported;
	FindUnsupported(With, Rules, Unsupported);
	return Unsupported.Contains(Parts.Num()) ? EDAPartProblem::NoSupport : EDAPartProblem::None;
}

EDAPartProblem FDAStructureParts::CheckRemove(const TArray<FDAStructurePart>& Parts, int32 Index, const FDAPartRules& Rules)
{
	if (!Parts.IsValidIndex(Index))
	{
		return EDAPartProblem::NotFound;
	}
	// Compared with before, so that a building which rules changed since would call unsound can still be taken apart.
	TArray<int32> Before;
	FindUnsupported(Parts, Rules, Before);
	Before.Remove(Index);
	TArray<FDAStructurePart> Without = Parts;
	Without.RemoveAt(Index);
	TArray<int32> After;
	FindUnsupported(Without, Rules, After);
	return After.Num() > Before.Num() ? EDAPartProblem::HoldsOthers : EDAPartProblem::None;
}

void FDAStructureParts::SortByBuildOrder(TArray<FDAStructurePart>& Parts)
{
	Parts.StableSort([](const FDAStructurePart& A, const FDAStructurePart& B) { return A.BuildOrder < B.BuildOrder; });
}

bool FDAStructureParts::Validate(const TArray<FDAStructurePart>& Parts, const FVector2D& PlotHalfExtent, const FDAPartRules& Rules, FString* OutReason)
{
	using namespace DAStructurePartsPrivate;
	TSet<uint64> Slots;
	Slots.Reserve(Parts.Num());
	for (const FDAStructurePart& Part : Parts)
	{
		switch (CheckPlace(Part, PlotHalfExtent, Rules))
		{
		case EDAPartProblem::None: break;
		case EDAPartProblem::BadStorey: return Refuse(OutReason, TEXT("a piece is on a storey it cannot be on"));
		case EDAPartProblem::OutsidePlot: return Refuse(OutReason, TEXT("a piece is outside the plot"));
		default: return Refuse(OutReason, TEXT("a piece has an unknown kind, material, turn or health"));
		}
		bool bTaken = false;
		Slots.Add(GetSlot(Part), &bTaken);
		if (bTaken)
		{
			return Refuse(OutReason, TEXT("two pieces are in the same place"));
		}
	}
	TArray<int32> Unsupported;
	FindUnsupported(Parts, Rules, Unsupported);
	return Unsupported.Num() == 0 || Refuse(OutReason, TEXT("a piece has nothing holding it up"));
}

void FDAStructureParts::FindUnsupported(const TArray<FDAStructurePart>& Parts, const FDAPartRules& Rules, TArray<int32>& OutIndices)
{
	using namespace DAStructurePartsPrivate;
	OutIndices.Reset();

	TMap<uint64, int32> BySlot;
	BySlot.Reserve(Parts.Num());
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		BySlot.Add(GetSlot(Parts[Index]), Index);
	}

	// Cells reached sideways from the nearest upright support; INDEX_NONE = not held up (yet).
	TArray<int32> Reach;
	Reach.Init(INDEX_NONE, Parts.Num());

	// Spread outwards one cell of reach at a time: pieces standing directly on another keep its reach, so they join the
	// ring being worked on; sideways steps go to the next ring. Each piece is therefore settled at its shortest reach.
	TArray<int32> Ring;
	TArray<int32> NextRing;
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (Parts[Index].Z == 0 && Parts[Index].Kind != EDAPartKind::Roof)
		{
			Reach[Index] = 0;
			Ring.Add(Index);
		}
	}

	for (int32 Distance = 0; Ring.Num() > 0; ++Distance)
	{
		const auto Support = [&](uint64 Slot, int32 NewReach, TArray<int32>& Into)
		{
			const int32* Found = BySlot.Find(Slot);
			if (Found && (Reach[*Found] == INDEX_NONE || NewReach < Reach[*Found]) && NewReach <= Rules.GetReach(Parts[*Found].Material))
			{
				Reach[*Found] = NewReach;
				Into.Add(*Found);
			}
		};

		// Ring grows while it is walked.
		for (int32 At = 0; At < Ring.Num(); ++At)
		{
			if (Reach[Ring[At]] != Distance)
			{
				// Queued by a sideways step, then found an upright support in the ring before.
				continue;
			}
			const FDAStructurePart& Part = Parts[Ring[At]];
			const int32 X = Part.X, Y = Part.Y, Z = Part.Z;
			if (IsEdgeKind(Part.Kind) && CarriesAbove(Part.Kind))
			{
				int32 DX = 0, DY = 0;
				TurnOffset(Part.Turn, DX, DY);
				Support(MakeEdgeSlot(X, Y, Z + 1, Part.Turn), Distance, Ring);
				Support(MakeSlot(X, Y, Z + 1, ESlot::Base), Distance, Ring);
				Support(MakeSlot(X, Y, Z + 1, ESlot::Roof), Distance, Ring);
				Support(MakeSlot(X + DX, Y + DY, Z + 1, ESlot::Base), Distance, Ring);
				Support(MakeSlot(X + DX, Y + DY, Z + 1, ESlot::Roof), Distance, Ring);
			}
			else if (Part.Kind == EDAPartKind::Pillar)
			{
				Support(MakeSlot(X, Y, Z + 1, ESlot::Middle), Distance, Ring);
				Support(MakeSlot(X, Y, Z + 1, ESlot::Base), Distance, Ring);
				Support(MakeSlot(X, Y, Z + 1, ESlot::Roof), Distance, Ring);
			}
			else if (Part.Kind == EDAPartKind::Foundation || Part.Kind == EDAPartKind::Floor)
			{
				Support(MakeSlot(X, Y, Z, ESlot::Middle), Distance, Ring);
				for (int32 Turn = 0; Turn < 4; ++Turn)
				{
					Support(MakeEdgeSlot(X, Y, Z, Turn), Distance, Ring);
				}
			}

			const bool bRoof = Part.Kind == EDAPartKind::Roof;
			if (bRoof || Part.Kind == EDAPartKind::Floor)
			{
				for (int32 Turn = 0; Turn < 4; ++Turn)
				{
					int32 DX = 0, DY = 0;
					TurnOffset(Turn, DX, DY);
					Support(MakeSlot(X + DX, Y + DY, Z, bRoof ? ESlot::Roof : ESlot::Base), Distance + 1, NextRing);
				}
			}
		}
		Ring = MoveTemp(NextRing);
		NextRing.Reset();
	}

	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (Reach[Index] == INDEX_NONE)
		{
			OutIndices.Add(Index);
		}
	}
}

void FDAStructureParts::MakeBill(const TArray<FDAStructurePart>& Parts, const FDAPartRules& Rules, TArray<FDAItemAmount>& OutBill)
{
	OutBill.Reset();
	const auto AddItem = [&OutBill](FName Item, int32 Count)
	{
		if (Item.IsNone() || Count <= 0)
		{
			return;
		}
		for (FDAItemAmount& Line : OutBill)
		{
			if (Line.GetItemId() == Item)
			{
				Line.Count += Count;
				return;
			}
		}
		OutBill.Emplace(Item, Count);
	};
	for (const FDAStructurePart& Part : Parts)
	{
		const FDAPartCost* Cost = Rules.Costs.FindByPredicate([&Part](const FDAPartCost& Entry)
		{
			return Entry.Kind == Part.Kind && Entry.Material == Part.Material;
		});
		if (!Cost)
		{
			AddItem(FDAPartRules::GetDefaultItem(Part.Material), Rules.DefaultCostCount);
			continue;
		}
		for (const FDAItemAmount& Item : Cost->Items)
		{
			AddItem(Item.GetItemId(), Item.Count);
		}
	}
	OutBill.Sort([](const FDAItemAmount& A, const FDAItemAmount& B) { return A.GetItemId().LexicalLess(B.GetItemId()); });
}
