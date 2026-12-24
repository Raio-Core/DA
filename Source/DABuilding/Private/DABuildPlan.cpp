// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DABuildPlan.h"
#include "DAStructureLedger.h"
#include "Math/RandomStream.h"

namespace DABuildPlanPrivate
{
	/** Rows of a house, front to back, under one ridge. */
	constexpr int32 HouseDepth = 2;
	/** One cell to climb in, and one at each end to step on and off. */
	constexpr int32 WidthForStairs = 3;

	class FLayout
	{
	public:
		explicit FLayout(TArray<FDAStructurePart>& InParts) : Parts(InParts) {}

		void Add(EDAPartKind Kind, EDAPartMaterial Material, int32 X, int32 Y, int32 Z, int32 Turn = 0)
		{
			FDAStructurePart& Part = Parts.AddDefaulted_GetRef();
			Part.Kind = Kind;
			Part.Material = Material;
			Part.X = static_cast<int8>(X);
			Part.Y = static_cast<int8>(Y);
			Part.Z = static_cast<int8>(Z);
			Part.Turn = static_cast<uint8>(Turn);
			Part.BuildOrder = static_cast<uint16>(Parts.Num() - 1);
		}

	private:
		TArray<FDAStructurePart>& Parts;
	};

	void AddHouse(const FDABuildTemplate& Template, const FDABuildMaterials& Materials, int32 Seed, TArray<FDAStructurePart>& OutParts)
	{
		FRandomStream Random(Seed);
		const int32 Width = Random.RandRange(FMath::Max(1, Template.MinWidth), FMath::Max3(1, Template.MinWidth, Template.MaxWidth));
		const int32 Wanted = Random.RandRange(FMath::Max(1, Template.MinStoreys), FMath::Max3(1, Template.MinStoreys, Template.MaxStoreys));
		const int32 Storeys = Width >= WidthForStairs ? Wanted : 1;
		const EDABuildBackRow BackRow = Template.BackRow == EDABuildBackRow::LeanTo && Storeys < 2 ? EDABuildBackRow::Yard : Template.BackRow;
		const bool bMirrored = Random.FRand() < 0.5f;

		const int32 Rows = HouseDepth + (BackRow != EDABuildBackRow::None ? 1 : 0);
		const int32 Front = Rows - 1 - Rows / 2;
		const int32 Back = Front - (HouseDepth - 1);
		const int32 Left = -(Width / 2);
		const int32 Right = Left + Width - 1;
		const int32 DoorAt = Random.RandRange(Left, Right);
		// Beside the foot of the stairs, never behind them.
		const int32 BackDoorAt = bMirrored ? Right : Left;
		const int32 StairsAt = Left + Width / 2;

		FLayout Layout(OutParts);
		const auto Wall = [&Layout, &Random, &Template, &Materials](int32 X, int32 Y, int32 Z, int32 Turn)
		{
			const bool bWindow = Random.FRand() < Template.WindowShare;
			Layout.Add(bWindow ? EDAPartKind::Window : EDAPartKind::Wall, Z == 0 ? Materials.GroundWalls : Materials.UpperWalls, X, Y, Z, Turn);
		};

		for (int32 X = Front; X >= (BackRow == EDABuildBackRow::LeanTo ? Back - 1 : Back); --X)
		{
			for (int32 Y = Left; Y <= Right; ++Y)
			{
				Layout.Add(EDAPartKind::Foundation, Materials.Foundation, X, Y, 0);
			}
		}

		for (int32 Z = 0; Z < Storeys; ++Z)
		{
			if (Z > 0)
			{
				// Every other flight starts at the other end, so that each one stands on a floor.
				const bool bFromLeft = ((Z - 1) % 2 == 0) != bMirrored;
				Layout.Add(EDAPartKind::Stairs, EDAPartMaterial::Timber, (Z - 1) % 2 == 0 ? Back : Front, StairsAt, Z - 1, bFromLeft ? 3 : 1);
				for (int32 X = Front; X >= Back; --X)
				{
					for (int32 Y = Left; Y <= Right; ++Y)
					{
						// Open over the stairs that come up here.
						if (Y != StairsAt || X != ((Z - 1) % 2 == 0 ? Back : Front))
						{
							Layout.Add(EDAPartKind::Floor, EDAPartMaterial::Timber, X, Y, Z);
						}
					}
				}
			}
			for (int32 Y = Left; Y <= Right; ++Y)
			{
				if (Z == 0 && Y == DoorAt)
				{
					Layout.Add(EDAPartKind::Doorway, Materials.GroundWalls, Front, Y, 0, 0);
				}
				else
				{
					Wall(Front, Y, Z, 0);
				}
			}
			for (int32 X = Front; X >= Back; --X)
			{
				Wall(X, Left, Z, 3);
				Wall(X, Right, Z, 1);
			}
			for (int32 Y = Left; Y <= Right; ++Y)
			{
				if (Z == 0 && Y == BackDoorAt && BackRow != EDABuildBackRow::None)
				{
					Layout.Add(EDAPartKind::Doorway, Materials.GroundWalls, Back, Y, 0, 2);
				}
				else
				{
					Wall(Back, Y, Z, 2);
				}
			}
		}

		for (int32 Y = Left; Y <= Right; ++Y)
		{
			Layout.Add(EDAPartKind::Roof, Materials.Roof, Front, Y, Storeys, 0);
			Layout.Add(EDAPartKind::Roof, Materials.Roof, Back, Y, Storeys, 2);
		}

		const int32 Behind = Back - 1;
		if (BackRow == EDABuildBackRow::LeanTo)
		{
			Wall(Behind, Left, 0, 3);
			Wall(Behind, Right, 0, 1);
			for (int32 Y = Left; Y <= Right; ++Y)
			{
				Wall(Behind, Y, 0, 2);
			}
			for (int32 Y = Left; Y <= Right; ++Y)
			{
				Layout.Add(EDAPartKind::Roof, Materials.Roof, Behind, Y, 1, 2);
			}
		}
		else if (BackRow == EDABuildBackRow::Yard)
		{
			// One side is left open as the way in.
			Layout.Add(EDAPartKind::Fence, EDAPartMaterial::Timber, Behind, bMirrored ? Left : Right, 0, bMirrored ? 3 : 1);
			for (int32 Y = Left; Y <= Right; ++Y)
			{
				Layout.Add(EDAPartKind::Fence, EDAPartMaterial::Timber, Behind, Y, 0, 2);
			}
		}
	}

	bool IsCell(int32 Value)
	{
		return Value >= MIN_int8 && Value <= MAX_int8;
	}

	int32 CountOf(const TArray<FDAItemAmount>& Items, FName Item)
	{
		int32 Count = 0;
		for (const FDAItemAmount& Line : Items)
		{
			Count += Line.GetItemId() == Item ? Line.Count : 0;
		}
		return Count;
	}
}

bool FDABuildPlans::MakeParts(const FDABuildTemplate& Template, const FDABuildMaterials& Materials, int32 Seed, const FVector2D& PlotHalfExtent,
	const FDAPartRules& Rules, int32 MaxPieces, TArray<FDAStructurePart>& OutParts, FString* OutReason)
{
	using namespace DABuildPlanPrivate;
	OutParts.Reset();
	const auto Refuse = [&OutParts, OutReason](const TCHAR* Reason)
	{
		OutParts.Reset();
		if (OutReason)
		{
			*OutReason = Reason;
		}
		return false;
	};

	if (Template.Pieces.Num() > 0)
	{
		FLayout Layout(OutParts);
		for (const FDABuildTemplatePiece& Piece : Template.Pieces)
		{
			// Checked here: a piece stores small numbers, and a wrong one would wrap round to a right one.
			if (!IsCell(Piece.Cell.X) || !IsCell(Piece.Cell.Y) || !IsCell(Piece.Cell.Z) || Piece.Turn < 0 || Piece.Turn > 3)
			{
				return Refuse(TEXT("a piece laid out by hand has a cell or turn out of range"));
			}
			if (OutParts.Num() >= MaxPieces)
			{
				return Refuse(TEXT("too many pieces"));
			}
			Layout.Add(Piece.Kind, Piece.Material, Piece.Cell.X, Piece.Cell.Y, Piece.Cell.Z, Piece.Turn);
		}
	}
	else if (Template.MinWidth > 20 || Template.MaxWidth > 20 || Template.MinStoreys > 6 || Template.MaxStoreys > 6)
	{
		// A config file can hold what the editor would not let in.
		return Refuse(TEXT("too wide or too high"));
	}
	else
	{
		AddHouse(Template, Materials, Seed, OutParts);
	}

	if (OutParts.Num() == 0)
	{
		return Refuse(TEXT("no pieces"));
	}
	if (OutParts.Num() > MaxPieces)
	{
		return Refuse(TEXT("too many pieces"));
	}
	if (!FDAStructureParts::Validate(OutParts, PlotHalfExtent, Rules, OutReason))
	{
		OutParts.Reset();
		return false;
	}
	return true;
}

TArray<FDAItemAmount> FDABuildPlans::PickDelivery(const FDAStructureRecord& Site, const FDAPartRules& Rules, float TargetProgress, const TMap<FName, int32>& Store)
{
	using namespace DABuildPlanPrivate;
	const TArray<FDAItemAmount>& Bill = Site.View.Request.Bill;
	const TArray<FDAItemAmount>& Delivered = Site.View.Delivered;
	const int32 NumParts = Site.Parts.Num();
	const int32 Target = TargetProgress >= 1.f ? NumParts
		: FMath::Clamp(FMath::FloorToInt32(static_cast<double>(NumParts) * FMath::Max(0.f, TargetProgress)), 0, NumParts);

	TArray<FDAItemAmount> Best;
	TMap<FName, int32> Needed;
	// One past the last piece stands for "the whole bill", which prices changed since the plan was drawn cannot alter.
	for (int32 Count = 1; Count <= NumParts + 1; ++Count)
	{
		const bool bWholeBill = Count > NumParts;
		if (!bWholeBill)
		{
			TArray<FDAItemAmount> Cost;
			FDAStructureParts::MakeBill({ Site.Parts[Count - 1] }, Rules, Cost);
			for (const FDAItemAmount& Line : Cost)
			{
				Needed.FindOrAdd(Line.GetItemId()) += Line.Count;
			}
		}
		TArray<FDAItemAmount> Offer;
		bool bEnough = true;
		for (const FDAItemAmount& Line : Bill)
		{
			const FName Item = Line.GetItemId();
			const int32 Missing = (bWholeBill ? Line.Count : FMath::Min(Line.Count, Needed.FindRef(Item))) - CountOf(Delivered, Item);
			if (Missing > 0)
			{
				bEnough &= Store.FindRef(Item) >= Missing;
				Offer.Emplace(Item, Missing);
			}
		}
		if (!bEnough)
		{
			break;
		}
		// Past today's target only to reach the next piece that costs something, so free pieces never stop the work.
		if (Count > Target && Best.Num() > 0 && !(bWholeBill && Target == NumParts))
		{
			break;
		}
		Best = MoveTemp(Offer);
	}
	return Best;
}

float FDABuildPlans::GetCovered(const TArray<FDAItemAmount>& Bill, const TMap<FName, int32>& Store)
{
	int64 Total = 0;
	int64 Have = 0;
	for (const FDAItemAmount& Line : Bill)
	{
		Total += FMath::Max(0, Line.Count);
		Have += FMath::Clamp(Store.FindRef(Line.GetItemId()), 0, FMath::Max(0, Line.Count));
	}
	return Total > 0 ? static_cast<float>(static_cast<double>(Have) / static_cast<double>(Total)) : 1.f;
}
