// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DATestCastle.h"
#include "DAStructureParts.h"

namespace DATestCastlePrivate
{
	/** Puts pieces down, skipping places that are taken: whatever is built first wins. */
	class FBuilder
	{
	public:
		TArray<FDAStructurePart> Parts;

		void Add(EDAPartKind Kind, int32 X, int32 Y, int32 Z, int32 Turn = 0, EDAPartMaterial Material = EDAPartMaterial::Stone)
		{
			FDAStructurePart Part;
			Part.Kind = Kind;
			Part.Material = Material;
			Part.X = static_cast<int8>(X);
			Part.Y = static_cast<int8>(Y);
			Part.Z = static_cast<int8>(Z);
			Part.Turn = static_cast<uint8>(Turn);
			bool bTaken = false;
			Slots.Add(FDAStructureParts::GetSlot(Part), &bTaken);
			if (!bTaken)
			{
				Parts.Add(Part);
			}
		}

		/** The outside edges of a block of cells. Every WindowEvery-th wall has a window; 0 = none. */
		void AddRing(EDAPartKind Kind, const FIntRect& Cells, int32 Z, EDAPartMaterial Material = EDAPartMaterial::Stone, int32 WindowEvery = 0)
		{
			const auto Pick = [Kind, WindowEvery](int32 At) { return WindowEvery > 0 && At % WindowEvery == 0 ? EDAPartKind::Window : Kind; };
			for (int32 X = Cells.Min.X; X <= Cells.Max.X; ++X)
			{
				Add(Pick(X), X, Cells.Max.Y, Z, 1, Material);
				Add(Pick(X), X, Cells.Min.Y, Z, 3, Material);
			}
			for (int32 Y = Cells.Min.Y; Y <= Cells.Max.Y; ++Y)
			{
				Add(Pick(Y), Cells.Max.X, Y, Z, 0, Material);
				Add(Pick(Y), Cells.Min.X, Y, Z, 2, Material);
			}
		}

		/** Every cell of a block, outermost first, so each floor joins one that is already held up. */
		void Fill(EDAPartKind Kind, const FIntRect& Cells, int32 Z, EDAPartMaterial Material = EDAPartMaterial::Stone)
		{
			for (FIntRect Ring = Cells; Ring.Min.X <= Ring.Max.X && Ring.Min.Y <= Ring.Max.Y; Ring.InflateRect(-1))
			{
				for (int32 X = Ring.Min.X; X <= Ring.Max.X; ++X)
				{
					for (int32 Y = Ring.Min.Y; Y <= Ring.Max.Y; ++Y)
					{
						if (X == Ring.Min.X || X == Ring.Max.X || Y == Ring.Min.Y || Y == Ring.Max.Y)
						{
							Add(Kind, X, Y, Z, 0, Material);
						}
					}
				}
			}
		}

	private:
		TSet<uint64> Slots;
	};

	constexpr int32 CurtainStoreys = 3;
	constexpr int32 TowerStoreys = 5;
	constexpr int32 KeepStoreys = 6;

	void AddTower(FBuilder& Builder, const FIntRect& Cells)
	{
		Builder.Fill(EDAPartKind::Foundation, Cells, 0);
		for (int32 Z = 0; Z < TowerStoreys; ++Z)
		{
			Builder.AddRing(EDAPartKind::Wall, Cells, Z, EDAPartMaterial::Stone, Z >= CurtainStoreys ? 2 : 0);
			Builder.Fill(EDAPartKind::Floor, Cells, Z + 1);
		}
		Builder.AddRing(EDAPartKind::Battlement, Cells, TowerStoreys);
	}

	void AddCurtain(FBuilder& Builder, const FIntRect& Outer, const FIntRect& Yard)
	{
		// The gate goes through both faces of the wall.
		Builder.Add(EDAPartKind::Doorway, Outer.Max.X, 0, 0, 0);
		Builder.Add(EDAPartKind::Doorway, Yard.Max.X, 0, 0, 0);
		for (int32 Z = 0; Z < CurtainStoreys; ++Z)
		{
			Builder.AddRing(EDAPartKind::Wall, Outer, Z);
			Builder.AddRing(EDAPartKind::Wall, Yard, Z, EDAPartMaterial::Stone, 3);
		}
		for (int32 At = Outer.Min.X; At <= Outer.Max.X; ++At)
		{
			for (const int32 Side : { Outer.Min.X, Outer.Max.X })
			{
				Builder.Add(EDAPartKind::Foundation, Side, At, 0);
				Builder.Add(EDAPartKind::Foundation, At, Side, 0);
				Builder.Add(EDAPartKind::Floor, Side, At, CurtainStoreys);
				Builder.Add(EDAPartKind::Floor, At, Side, CurtainStoreys);
			}
		}
		Builder.AddRing(EDAPartKind::Battlement, Outer, CurtainStoreys);
		Builder.AddRing(EDAPartKind::Fence, Yard, CurtainStoreys, EDAPartMaterial::Timber);
	}

	void AddKeep(FBuilder& Builder, const FIntRect& Cells)
	{
		Builder.Fill(EDAPartKind::Foundation, Cells, 0);
		Builder.Add(EDAPartKind::Doorway, Cells.Max.X, 0, 0, 0);
		TArray<FIntVector> StairWells;
		for (int32 Z = 0; Z < KeepStoreys; ++Z)
		{
			// Stairs swap sides, so each flight stands on a floor.
			const int32 Side = Z % 2 == 0 ? 2 : -2;
			Builder.Add(EDAPartKind::Stairs, 2, Side, Z, 0, EDAPartMaterial::Timber);
			StairWells.Add(FIntVector(2, Side, Z + 1));
			Builder.AddRing(EDAPartKind::Wall, Cells, Z, EDAPartMaterial::Stone, Z > 0 ? 2 : 0);
			for (int32 X = -3; X <= 3; X += 3)
			{
				for (int32 Y = -3; Y <= 3; Y += 3)
				{
					Builder.Add(EDAPartKind::Pillar, X, Y, Z, 0, EDAPartMaterial::Timber);
				}
			}
			Builder.Fill(EDAPartKind::Floor, Cells, Z + 1, EDAPartMaterial::Timber);
		}
		Builder.AddRing(EDAPartKind::Battlement, Cells, KeepStoreys);
		Builder.Parts.RemoveAll([&StairWells](const FDAStructurePart& Part)
		{
			return Part.Kind == EDAPartKind::Floor && StairWells.Contains(FIntVector(Part.X, Part.Y, Part.Z));
		});
	}

	/** Two cells deep, so its two slopes meet in a ridge. */
	void AddHall(FBuilder& Builder, const FIntRect& Cells, EDAPartMaterial Walls, EDAPartMaterial Roof)
	{
		constexpr int32 Storeys = 2;
		Builder.Fill(EDAPartKind::Foundation, Cells, 0);
		Builder.Add(EDAPartKind::Doorway, (Cells.Min.X + Cells.Max.X) / 2, Cells.Min.Y, 0, 3, Walls);
		for (int32 Z = 0; Z < Storeys; ++Z)
		{
			Builder.AddRing(EDAPartKind::Wall, Cells, Z, Walls, 2);
			if (Z > 0)
			{
				Builder.Fill(EDAPartKind::Floor, Cells, Z, EDAPartMaterial::Timber);
			}
		}
		for (int32 X = Cells.Min.X; X <= Cells.Max.X; ++X)
		{
			Builder.Add(EDAPartKind::Roof, X, Cells.Min.Y, Storeys, 3, Roof);
			Builder.Add(EDAPartKind::Roof, X, Cells.Max.Y, Storeys, 1, Roof);
		}
	}

	/** Ground up, and on each storey floors, then what stands on them, then roofs. */
	int32 GetStage(const FDAStructurePart& Part)
	{
		const bool bBase = Part.Kind == EDAPartKind::Foundation || Part.Kind == EDAPartKind::Floor;
		return Part.Z * 3 + (bBase ? 0 : (Part.Kind == EDAPartKind::Roof ? 2 : 1));
	}
}

void FDATestCastle::Make(int32 Count, TArray<FDAStructurePart>& OutParts)
{
	using namespace DATestCastlePrivate;
	const auto Block = [](int32 MinX, int32 MinY, int32 MaxX, int32 MaxY) { return FIntRect(FIntPoint(MinX, MinY), FIntPoint(MaxX, MaxY)); };
	constexpr int32 Edge = HalfCells;
	constexpr int32 Inner = HalfCells - 2;

	FBuilder Builder;
	AddTower(Builder, Block(-Edge, -Edge, -Inner, -Inner));
	AddTower(Builder, Block(-Edge, Inner, -Inner, Edge));
	AddTower(Builder, Block(Inner, -Edge, Edge, -Inner));
	AddTower(Builder, Block(Inner, Inner, Edge, Edge));
	AddCurtain(Builder, Block(-Edge, -Edge, Edge, Edge), Block(-Edge + 1, -Edge + 1, Edge - 1, Edge - 1));
	AddKeep(Builder, Block(-4, -4, 4, 4));
	AddHall(Builder, Block(-7, 7, 0, 8), EDAPartMaterial::Timber, EDAPartMaterial::Thatch);
	AddHall(Builder, Block(2, 7, 8, 8), EDAPartMaterial::Stone, EDAPartMaterial::Stone);
	AddHall(Builder, Block(-7, -8, 0, -7), EDAPartMaterial::Timber, EDAPartMaterial::Thatch);
	AddHall(Builder, Block(2, -8, 8, -7), EDAPartMaterial::Stone, EDAPartMaterial::Stone);

	Builder.Parts.StableSort([](const FDAStructurePart& A, const FDAStructurePart& B) { return GetStage(A) < GetStage(B); });
	// The yard is paved last, so a slightly shorter list only leaves some of it bare.
	Builder.Fill(EDAPartKind::Foundation, Block(-Edge, -Edge, Edge, Edge), 0);

	OutParts = MoveTemp(Builder.Parts);
	OutParts.SetNum(FMath::Clamp(Count, 0, OutParts.Num()));
	// A list cut off in the middle of a floor may leave a few cells hanging.
	TArray<int32> Hanging;
	FDAStructureParts::FindUnsupported(OutParts, FDAPartRules(), Hanging);
	for (int32 At = Hanging.Num() - 1; At >= 0; --At)
	{
		OutParts.RemoveAt(Hanging[At]);
	}
	for (int32 Index = 0; Index < OutParts.Num(); ++Index)
	{
		OutParts[Index].BuildOrder = static_cast<uint16>(Index);
	}
}
