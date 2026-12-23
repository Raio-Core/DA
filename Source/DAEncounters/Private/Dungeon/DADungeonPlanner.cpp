// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonPlanner.h"
#include "Dungeon/DADungeonKit.h"
#include "Math/RandomStream.h"

namespace DADungeonPlannerPrivate
{
	constexpr int32 TriesPerRoom = 200;
	/** After this many tries from the last room, the main way carries on from any earlier one. */
	constexpr int32 TriesFromLast = 30;

	class FPlanner
	{
	public:
		FPlanner(int32 Seed, const FDADungeonRules& InRules) : Rules(InRules), Random(Seed)
		{
			Layout.DressingSeed = Seed;
		}

		FDADungeonLayout Run()
		{
			const int32 MainRooms = FMath::Clamp(Rules.MainRooms, 2, 16);
			const int32 SideRooms = FMath::Clamp(Rules.SideRooms, 0, 8);
			const int32 MinSize = FMath::Clamp(Rules.MinRoomSize, 1, FDADungeonKit::MaxRoomSize);
			const int32 MaxSize = FMath::Clamp(Rules.MaxRoomSize, MinSize, FDADungeonKit::MaxRoomSize);
			const int32 BossSize = FMath::Clamp(Rules.BossRoomSize, 1, FDADungeonKit::MaxRoomSize);
			const int32 MaxSideSize = FMath::Clamp(Rules.MaxSideRoomSize, 1, FDADungeonKit::MaxRoomSize);
			const int32 Flights = FMath::Clamp(Rules.StairFlights, 0, MainRooms - 1);

			FDADungeonRoom First;
			First.Kind = EDADungeonRoomKind::Chamber;
			First.Size = FIntPoint(3, 3);
			AddRoom(First);
			TArray<int32> Main = { 0 };
			AddMarker(EDADungeonMarkerKind::Entrance, 0);
			if (Rules.bOpenEntrance)
			{
				// The way in is from -X; nothing may be built in front of it.
				Layout.Doors.Add({ FIntVector(0, 1, 0), 2, false });
				for (int32 Ahead = 1; Ahead <= 3; ++Ahead)
				{
					Taken.Add(FIntPoint(-Ahead, 1));
				}
			}

			for (int32 Step = 1; Step < MainRooms; ++Step)
			{
				// Spreads the flights evenly over the steps between rooms.
				const bool bDown = Step * Flights / (MainRooms - 1) > (Step - 1) * Flights / (MainRooms - 1);
				const bool bLast = Step == MainRooms - 1;
				FDADungeonRoom Room;
				Room.Kind = bLast || Random.RandRange(0, 99) < Rules.CryptChance ? EDADungeonRoomKind::Crypt : EDADungeonRoomKind::Chamber;
				Room.Size = bLast ? FIntPoint(BossSize, BossSize) : RandomSize(MinSize, MaxSize);
				const int32 Added = Attach(Main, true, Room, bDown);
				if (Added == INDEX_NONE)
				{
					continue;
				}
				Main.Add(Added);
				AddMarker(bLast ? EDADungeonMarkerKind::Boss : EDADungeonMarkerKind::Enemies, Added);
			}

			for (int32 Side = 0; Side < SideRooms; ++Side)
			{
				FDADungeonRoom Room;
				Room.Kind = EDADungeonRoomKind::Crypt;
				Room.Size = RandomSize(FMath::Min(2, MaxSideSize), MaxSideSize);
				const int32 Added = Attach(Main, false, Room, false);
				if (Added != INDEX_NONE)
				{
					AddMarker(EDADungeonMarkerKind::Treasure, Added);
				}
			}
			return MoveTemp(Layout);
		}

	private:
		/** Two rolls in a fixed order: compilers may evaluate the arguments of one call in any order. */
		FIntPoint RandomSize(int32 Min, int32 Max)
		{
			FIntPoint Size;
			Size.X = Random.RandRange(Min, Max);
			Size.Y = Random.RandRange(Min, Max);
			return Size;
		}

		/** Joins Room to one of Bases by a corridor or a flight of stairs. INDEX_NONE if there is no space. */
		int32 Attach(const TArray<int32>& Bases, bool bPreferLast, FDADungeonRoom Room, bool bDown)
		{
			for (int32 Try = 0; Try < TriesPerRoom; ++Try)
			{
				const int32 BaseIndex = bPreferLast && Try < TriesFromLast ? Bases.Last() : Bases[Random.RandRange(0, Bases.Num() - 1)];
				const FDADungeonRoom Base = Layout.Rooms[BaseIndex];
				const uint8 Turn = static_cast<uint8>(Random.RandRange(0, 3));
				const FIntPoint Step = FDADungeonKit::StepOf(Turn);

				// Out through a random cell on that side of the base, and in through a random cell of the new room.
				const FIntPoint Exit = SideCell(Base, Turn);
				const int32 Length = bDown ? 2 : Random.RandRange(1, FMath::Clamp(Rules.MaxCorridor, 1, FDADungeonKit::MaxRoomSize));
				const FIntPoint Entry(Exit.X + Step.X * (Length + 1), Exit.Y + Step.Y * (Length + 1));
				Room.Cell = FIntVector(0, 0, Base.Cell.Z - (bDown ? 1 : 0));
				const FIntPoint Inside = SideCell(Room, static_cast<uint8>((Turn + 2) % 4));
				Room.Cell.X = Entry.X - Inside.X;
				Room.Cell.Y = Entry.Y - Inside.Y;

				FDADungeonRoom Way;
				Way.Kind = bDown ? EDADungeonRoomKind::Stairs : EDADungeonRoomKind::Corridor;
				Way.Turn = Turn;
				const FIntPoint WayFirst(Exit.X + Step.X, Exit.Y + Step.Y);
				const FIntPoint WayLast(Exit.X + Step.X * Length, Exit.Y + Step.Y * Length);
				const FIntPoint WayMin(FMath::Min(WayFirst.X, WayLast.X), FMath::Min(WayFirst.Y, WayLast.Y));
				const FIntPoint WayMax(FMath::Max(WayFirst.X, WayLast.X), FMath::Max(WayFirst.Y, WayLast.Y));
				Way.Size = FIntPoint(WayMax.X - WayMin.X + 1, WayMax.Y - WayMin.Y + 1);
				Way.Cell = bDown ? FIntVector(WayFirst.X, WayFirst.Y, Base.Cell.Z) : FIntVector(WayMin.X, WayMin.Y, Base.Cell.Z);

				// A clear cell all round the new room keeps rock between rooms, deep enough for burial niches on both sides.
				const FIntPoint RoomMin(Room.Cell.X - 1, Room.Cell.Y - 1);
				const FIntPoint RoomMax(Room.Cell.X + Room.Size.X, Room.Cell.Y + Room.Size.Y);
				if (!IsClear(WayMin, WayMax) || !IsClear(RoomMin, RoomMax))
				{
					continue;
				}

				Layout.Doors.Add({ FIntVector(Exit.X, Exit.Y, Base.Cell.Z), Turn, bDown });
				Layout.Doors.Add({ FIntVector(WayLast.X, WayLast.Y, Room.Cell.Z), Turn, bDown });
				AddRoom(Way);
				return AddRoom(Room);
			}
			return INDEX_NONE;
		}

		/** A random column of the room along one of its sides. */
		FIntPoint SideCell(const FDADungeonRoom& Room, uint8 Side)
		{
			const FIntPoint Step = FDADungeonKit::StepOf(Side);
			const int32 X = Step.X > 0 ? Room.Size.X - 1 : Step.X < 0 ? 0 : Random.RandRange(0, Room.Size.X - 1);
			const int32 Y = Step.Y > 0 ? Room.Size.Y - 1 : Step.Y < 0 ? 0 : Random.RandRange(0, Room.Size.Y - 1);
			return FIntPoint(Room.Cell.X + X, Room.Cell.Y + Y);
		}

		bool IsClear(const FIntPoint& Min, const FIntPoint& Max) const
		{
			for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
			{
				for (int32 X = Min.X; X <= Max.X; ++X)
				{
					if (Taken.Contains(FIntPoint(X, Y)))
					{
						return false;
					}
				}
			}
			return true;
		}

		int32 AddRoom(const FDADungeonRoom& Room)
		{
			if (Room.Kind == EDADungeonRoomKind::Stairs)
			{
				const FIntPoint Step = FDADungeonKit::StepOf(Room.Turn);
				Taken.Add(FIntPoint(Room.Cell.X, Room.Cell.Y));
				Taken.Add(FIntPoint(Room.Cell.X + Step.X, Room.Cell.Y + Step.Y));
			}
			else
			{
				for (int32 Y = 0; Y < Room.Size.Y; ++Y)
				{
					for (int32 X = 0; X < Room.Size.X; ++X)
					{
						Taken.Add(FIntPoint(Room.Cell.X + X, Room.Cell.Y + Y));
					}
				}
			}
			return Layout.Rooms.Add(Room);
		}

		void AddMarker(EDADungeonMarkerKind Kind, int32 Room)
		{
			Layout.Markers.Add({ Kind, Room });
		}

		const FDADungeonRules Rules;
		FRandomStream Random;
		FDADungeonLayout Layout;
		TSet<FIntPoint> Taken;
	};
}

FDADungeonRules FDADungeonRules::BanditHideout()
{
	FDADungeonRules Rules;
	Rules.MainRooms = 5;
	Rules.SideRooms = 3;
	Rules.StairFlights = 0;
	Rules.MaxCorridor = 2;
	Rules.MinRoomSize = 3;
	Rules.MaxRoomSize = 5;
	Rules.BossRoomSize = 6;
	Rules.MaxSideRoomSize = 3;
	Rules.CryptChance = 60;
	return Rules;
}

FDADungeonRules FDADungeonRules::RootrotWarren()
{
	FDADungeonRules Rules;
	Rules.MainRooms = 7;
	Rules.SideRooms = 4;
	Rules.StairFlights = 3;
	Rules.MaxCorridor = 4;
	Rules.MinRoomSize = 2;
	Rules.MaxRoomSize = 4;
	Rules.BossRoomSize = 6;
	Rules.MaxSideRoomSize = 3;
	Rules.CryptChance = 40;
	return Rules;
}

FDADungeonLayout FDADungeonPlanner::Plan(int32 Seed, const FDADungeonRules& Rules)
{
	return DADungeonPlannerPrivate::FPlanner(Seed, Rules).Run();
}
