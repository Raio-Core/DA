// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonMap.h"
#include "Dungeon/DADungeonKit.h"

namespace DADungeonMapPrivate
{
	/** Furniture whose middle is this close to where someone would walk is in the way. */
	constexpr double ObstacleRange = 100.0;
	/** This close to a doorway counts as standing in it. */
	constexpr double DoorwayRange = 60.0;

	bool IsObstacle(EDADungeonPiece Piece)
	{
		switch (Piece)
		{
		case EDADungeonPiece::Pillar:
		case EDADungeonPiece::Brazier:
		case EDADungeonPiece::Coffin:
		case EDADungeonPiece::Firepit:
		case EDADungeonPiece::TentSheet:
		case EDADungeonPiece::Boulder:
		case EDADungeonPiece::Crate:
		case EDADungeonPiece::Barrel:
			return true;
		default:
			return false;
		}
	}

	FVector2D MiddleOf(const FIntPoint& Column)
	{
		return FVector2D((Column.X + 0.5) * FDADungeonKit::CellSize, (Column.Y + 0.5) * FDADungeonKit::CellSize);
	}

	FVector2D EdgeOf(const FIntPoint& Column, uint8 Side)
	{
		const FIntPoint Step = FDADungeonKit::StepOf(Side);
		return MiddleOf(Column) + FVector2D(Step.X, Step.Y) * (FDADungeonKit::CellSize * 0.5);
	}

	uint8 Opposite(uint8 Side)
	{
		return static_cast<uint8>((Side + 2) % 4);
	}

	uint8 BitOf(uint8 Side)
	{
		return static_cast<uint8>(1 << (Side % 4));
	}
}

FIntPoint FDADungeonMap::ColumnAt(const FVector& Place)
{
	return FIntPoint(FMath::FloorToInt32(Place.X / FDADungeonKit::CellSize), FMath::FloorToInt32(Place.Y / FDADungeonKit::CellSize));
}

void FDADungeonMap::Build(const FDADungeonLayout& Layout, const TArray<FDADungeonPlacement>& Placements)
{
	using namespace DADungeonMapPrivate;
	Reset();
	for (int32 Index = 0; Index < Layout.Rooms.Num(); ++Index)
	{
		const FDADungeonRoom& Room = Layout.Rooms[Index];
		const FIntPoint First(Room.Cell.X, Room.Cell.Y);
		if (Room.Kind == EDADungeonRoomKind::Stairs)
		{
			Cells.Add(First).Room = Index;
			Cells.Add(First + FDADungeonKit::StepOf(Room.Turn)).Room = Index;
			continue;
		}
		for (int32 Y = 0; Y < Room.Size.Y; ++Y)
		{
			for (int32 X = 0; X < Room.Size.X; ++X)
			{
				Cells.Add(First + FIntPoint(X, Y)).Room = Index;
			}
		}
	}

	TArray<FVector2D> Obstacles;
	for (const FDADungeonPlacement& Placement : Placements)
	{
		if (IsObstacle(Placement.Piece))
		{
			Obstacles.Add(FVector2D(Placement.Transform.GetLocation()));
		}
	}
	const auto IsBlocked = [&Obstacles](const FVector2D& Place)
	{
		return Obstacles.ContainsByPredicate([&Place](const FVector2D& Obstacle)
		{
			return FVector2D::DistSquared(Place, Obstacle) < FMath::Square(ObstacleRange);
		});
	};

	for (TPair<FIntPoint, FCell>& Entry : Cells)
	{
		Entry.Value.bBlocked = IsBlocked(MiddleOf(Entry.Key));
		for (uint8 Side = 0; Side < 4; ++Side)
		{
			const FCell* Neighbour = Cells.Find(Entry.Key + FDADungeonKit::StepOf(Side));
			if (Neighbour && Neighbour->Room == Entry.Value.Room && !IsBlocked(EdgeOf(Entry.Key, Side)))
			{
				Entry.Value.Open |= BitOf(Side);
			}
		}
	}
	for (const FDADungeonDoor& Door : Layout.Doors)
	{
		const FIntPoint Column(Door.Cell.X, Door.Cell.Y);
		FCell* Near = Cells.Find(Column);
		FCell* Far = Cells.Find(Column + FDADungeonKit::StepOf(Door.Side));
		// A door with nothing behind it leads out of the dungeon.
		if (Near && Far)
		{
			Near->Open |= BitOf(Door.Side);
			Far->Open |= BitOf(Opposite(Door.Side));
		}
	}
}

int32 FDADungeonMap::FindRoom(const FVector& Place) const
{
	const FCell* Cell = Cells.Find(ColumnAt(Place));
	return Cell ? Cell->Room : INDEX_NONE;
}

bool FDADungeonMap::FindWay(const FVector& From, const FVector& To, FDADungeonStep& OutStep) const
{
	using namespace DADungeonMapPrivate;
	const FIntPoint Start = ColumnAt(From);
	const FIntPoint Goal = ColumnAt(To);
	const FCell* StartCell = Cells.Find(Start);
	const FCell* GoalCell = Cells.Find(Goal);
	if (!StartCell || !GoalCell)
	{
		return false;
	}
	OutStep.Next = To;
	OutStep.Length = FVector::Dist2D(From, To);
	if (Start == Goal)
	{
		return true;
	}

	// Breadth first from the goal, so each cell reached knows its side towards the goal.
	TMap<FIntPoint, uint8> Towards;
	TArray<FIntPoint> Queue = { Goal };
	Towards.Add(Goal, 0);
	for (int32 Head = 0; Head < Queue.Num() && !Towards.Contains(Start); ++Head)
	{
		const FIntPoint Column = Queue[Head];
		const FCell& Cell = Cells.FindChecked(Column);
		for (uint8 Side = 0; Side < 4; ++Side)
		{
			const FIntPoint Other = Column + FDADungeonKit::StepOf(Side);
			if ((Cell.Open & BitOf(Side)) == 0 || Towards.Contains(Other) || (Cells.FindChecked(Other).bBlocked && Other != Start))
			{
				continue;
			}
			Towards.Add(Other, Opposite(Side));
			Queue.Add(Other);
		}
	}
	if (!Towards.Contains(Start))
	{
		return false;
	}

	const uint8 FirstSide = Towards.FindChecked(Start);
	const FVector2D FirstEdge = EdgeOf(Start, FirstSide);
	const FIntPoint Second = Start + FDADungeonKit::StepOf(FirstSide);
	if (StartCell->Room != GoalCell->Room)
	{
		double Length = FVector2D::Distance(FVector2D(From), FirstEdge);
		FVector2D LastEdge = FirstEdge;
		for (FIntPoint Column = Second; Column != Goal; )
		{
			const uint8 Side = Towards.FindChecked(Column);
			const FVector2D Edge = EdgeOf(Column, Side);
			Length += FVector2D::Distance(LastEdge, Edge);
			LastEdge = Edge;
			Column = Column + FDADungeonKit::StepOf(Side);
		}
		OutStep.Length = Length + FVector2D::Distance(LastEdge, FVector2D(To));
	}

	// To the middle of the doorway first, so nobody cuts the corner into the wall beside it, and then on into the next cell.
	if (FVector2D::DistSquared(FVector2D(From), FirstEdge) > FMath::Square(DoorwayRange))
	{
		OutStep.Next = FVector(FirstEdge.X, FirstEdge.Y, From.Z);
	}
	else
	{
		const FVector2D Middle = MiddleOf(Second);
		OutStep.Next = FVector(Middle.X, Middle.Y, From.Z);
	}
	return true;
}
