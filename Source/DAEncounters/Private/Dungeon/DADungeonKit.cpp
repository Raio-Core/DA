// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonKit.h"
#include "Math/RandomStream.h"

namespace DADungeonKitPrivate
{
	/** From the middle of a cell to the pivot of a piece that covers local X 0 to 400 and Y -400 to 0. */
	const FVector WallPivot(-200.0, 200.0, 0.0);
	/** The same for stairs, which cover local X -400 to 0. */
	const FVector StairsPivot(200.0, 200.0, 0.0);
	/** Middle of a crypt wall's niches, from the wall's pivot, and the height of the two shelves. */
	const FVector NicheMiddle(-68.0, -200.0, 0.0);
	constexpr double NicheHeights[] = { 69.0, 241.0 };
	constexpr double TorchHeight = 140.0;
	/** Under the vault ledge. */
	constexpr double CorridorTorchHeight = 100.0;

	// ---- Bandit Hideout ----

	/** Brings a torch out from inside the logs. */
	constexpr double PalisadeTorchOffset = 18.0;
	constexpr int32 LogsPerWall = 9;
	constexpr double LogSpacing = FDADungeonKit::CellSize / LogsPerWall;
	/** Logs this close to the middle of a doorway are left out: 230 stays free, as in a DoorWall. */
	constexpr double GateHalfWidth = 138.0;
	/** Middle of the posts beside a way as wide as the cell. */
	constexpr double WideGateHalfWidth = 178.0;
	constexpr double GateBeamHeight = 320.0;
	/** From the corner of a yard to the middle of a tent. */
	constexpr double TentInset = 135.0;
	constexpr double TentHalfLength = 115.0;
	constexpr double TentHalfWidth = 115.0;
	constexpr double TentHeight = 190.0;
	constexpr double TowerHalfWidth = 150.0;
	constexpr double TowerDeckHeight = 450.0;

	// ---- Rootrot Warren ----

	/** Middle of the boulders that narrow a cell-wide opening to a doorway. */
	constexpr double DoorBoulderOffset = 175.0;
	constexpr double LintelHeight = 300.0;
	/** Boulders as tall as the opening. */
	constexpr double DoorBoulderStretch = 2.2;

	/** From the corner of a room to the middle of goods or a boulder: clear of the path through the middle of the cell. */
	constexpr double CornerThingInset = 80.0;

	FIntPoint ColumnOf(const FIntVector& Cell)
	{
		return FIntPoint(Cell.X, Cell.Y);
	}

	/** The side between two cells has one key, whichever cell it is asked from. */
	FIntVector EdgeKey(const FIntPoint& Column, int32 Storey, uint8 Side)
	{
		const FIntPoint Step = FDADungeonKit::StepOf(Side);
		return FIntVector(Column.X * 2 + Step.X, Column.Y * 2 + Step.Y, Storey);
	}

	uint8 Opposite(uint8 Side)
	{
		return static_cast<uint8>((Side + 2) % 4);
	}

	double YawOf(uint8 Turn)
	{
		return 90.0 * (Turn % 4);
	}

	FVector CellMiddle(const FIntPoint& Column, int32 Storey)
	{
		return FVector((Column.X + 0.5) * FDADungeonKit::CellSize, (Column.Y + 0.5) * FDADungeonKit::CellSize, Storey * FDADungeonKit::StoreyHeight);
	}

	TArray<FIntPoint> ColumnsOf(const FDADungeonRoom& Room)
	{
		TArray<FIntPoint> Columns;
		const FIntPoint First = ColumnOf(Room.Cell);
		if (Room.Kind == EDADungeonRoomKind::Stairs)
		{
			Columns.Add(First);
			Columns.Add(First + FDADungeonKit::StepOf(Room.Turn));
			return Columns;
		}
		for (int32 Y = 0; Y < Room.Size.Y; ++Y)
		{
			for (int32 X = 0; X < Room.Size.X; ++X)
			{
				Columns.Add(First + FIntPoint(X, Y));
			}
		}
		return Columns;
	}

	/** Whether someone in the room can walk up to this side of the column on this storey. */
	bool CanHaveDoor(const FDADungeonRoom& Room, const FIntPoint& Column, int32 Storey, uint8 Side)
	{
		if (Room.Kind != EDADungeonRoomKind::Stairs)
		{
			return Storey == Room.Cell.Z;
		}
		return Column == ColumnOf(Room.Cell)
			? Storey == Room.Cell.Z && Side == Opposite(Room.Turn)
			: Storey == Room.Cell.Z - 1 && Side == Room.Turn;
	}

	/** Builds the meshes of one layout that has passed Validate. */
	class FAssembler
	{
	public:
		FAssembler(const FDADungeonLayout& InLayout, const FDADungeonDressing& InDressing, EDADungeonKitType InKit)
			: Layout(InLayout), Dressing(InDressing), Kit(InKit), Random(InLayout.DressingSeed)
		{
			for (int32 Index = 0; Index < Layout.Rooms.Num(); ++Index)
			{
				for (const FIntPoint& Column : ColumnsOf(Layout.Rooms[Index]))
				{
					RoomByColumn.Add(Column, Index);
				}
			}
			for (const FDADungeonDoor& Door : Layout.Doors)
			{
				ArchByEdge.Add(EdgeKey(ColumnOf(Door.Cell), Door.Cell.Z, Door.Side), Door.bArch);
			}
		}

		TArray<FDADungeonPlacement> Run()
		{
			for (int32 Index = 0; Index < Layout.Rooms.Num(); ++Index)
			{
				const FDADungeonRoom& Room = Layout.Rooms[Index];
				if (Room.Kind == EDADungeonRoomKind::Stairs)
				{
					AddStairs(Room);
				}
				else
				{
					AddFloorAndCeiling(Room);
				}
				AddWalls(Room, Index);
				if (Room.Kind == EDADungeonRoomKind::Chamber || Room.Kind == EDADungeonRoomKind::Crypt)
				{
					switch (Kit)
					{
					case EDADungeonKitType::BanditHideout:
						AddCampFurniture(Room, Index);
						break;
					case EDADungeonKitType::RootrotWarren:
						AddWarrenFurniture(Room, Index);
						break;
					default:
						AddFurniture(Room, Index);
						break;
					}
				}
			}
			return MoveTemp(Placements);
		}

	private:
		void Add(EDADungeonPiece Piece, double Yaw, const FVector& Location)
		{
			Placements.Add({ Piece, FTransform(FRotator(0.0, Yaw, 0.0), Location) });
		}

		/** Pivot is given from the middle of the cell, before turning. */
		void AddTurned(EDADungeonPiece Piece, const FVector& Middle, double Yaw, const FVector& Pivot)
		{
			Add(Piece, Yaw, Middle + FRotator(0.0, Yaw, 0.0).RotateVector(Pivot));
		}

		void AddScaled(EDADungeonPiece Piece, double Yaw, const FVector& Location, const FVector& Scale)
		{
			Placements.Add({ Piece, FTransform(FRotator(0.0, Yaw, 0.0), Location, Scale) });
		}

		void AddFloorAndCeiling(const FDADungeonRoom& Room)
		{
			for (const FIntPoint& Column : ColumnsOf(Room))
			{
				const FVector Middle = CellMiddle(Column, Room.Cell.Z);
				Add(EDADungeonPiece::Floor, 0.0, Middle);
				if (Kit == EDADungeonKitType::BanditHideout)
				{
					continue;
				}
				AddTurned(EDADungeonPiece::Ceiling, Middle + FVector(0.0, 0.0, FDADungeonKit::StoreyHeight), 0.0, WallPivot);
				if (Kit == EDADungeonKitType::RootrotWarren)
				{
					AddCellRoots(Middle, Room.Kind == EDADungeonRoomKind::Crypt);
					continue;
				}
				if (Room.Kind != EDADungeonRoomKind::Corridor || !Dressing.bVaultedCorridors)
				{
					continue;
				}
				// A vault comes down over both long sides, so a cell with a way out through one keeps the flat ceiling.
				const uint8 Sides[] = { static_cast<uint8>((Room.Turn + 1) % 4), static_cast<uint8>((Room.Turn + 3) % 4) };
				if (ArchByEdge.Contains(EdgeKey(Column, Room.Cell.Z, Sides[0])) || ArchByEdge.Contains(EdgeKey(Column, Room.Cell.Z, Sides[1])))
				{
					continue;
				}
				const FVector VaultMiddle = Middle + FVector(0.0, 0.0, FDADungeonKit::VaultHeight);
				AddTurned(EDADungeonPiece::Vault, VaultMiddle, YawOf(Room.Turn), WallPivot);
				for (const uint8 Side : Sides)
				{
					AddTurned(EDADungeonPiece::VaultLedge, VaultMiddle, YawOf(Opposite(Side)), WallPivot);
				}
			}
		}

		void AddStairs(const FDADungeonRoom& Room)
		{
			const TArray<FIntPoint> Columns = ColumnsOf(Room);
			const int32 Bottom = Room.Cell.Z - 1;
			const FVector HalfStorey(0.0, 0.0, FDADungeonKit::StoreyHeight * 0.5);
			AddTurned(EDADungeonPiece::Stairs, CellMiddle(Columns[0], Bottom) + HalfStorey, YawOf(Room.Turn), StairsPivot);
			AddTurned(EDADungeonPiece::Stairs, CellMiddle(Columns[1], Bottom), YawOf(Room.Turn), StairsPivot);
			for (const FIntPoint& Column : Columns)
			{
				if (Kit == EDADungeonKitType::BanditHideout)
				{
					break;
				}
				AddTurned(EDADungeonPiece::Ceiling, CellMiddle(Column, Room.Cell.Z + 1), 0.0, WallPivot);
			}
			if (!Dressing.bStairTorches)
			{
				return;
			}
			// One torch per half flight, on the left going down, 160 above the middle step.
			const double WallYaw = YawOf(static_cast<uint8>((Room.Turn + 1) % 4));
			AddTorch(CellMiddle(Columns[0], Room.Cell.Z), WallYaw, 60.0);
			AddTorch(CellMiddle(Columns[1], Bottom), WallYaw, 260.0);
		}

		void AddWalls(const FDADungeonRoom& Room, int32 RoomIndex)
		{
			const bool bStairs = Room.Kind == EDADungeonRoomKind::Stairs;
			int32 WallCount = 0;
			for (int32 Storey = bStairs ? Room.Cell.Z - 1 : Room.Cell.Z; Storey <= Room.Cell.Z; ++Storey)
			{
				for (const FIntPoint& Column : ColumnsOf(Room))
				{
					for (uint8 Side = 0; Side < 4; ++Side)
					{
						const int32* Neighbour = RoomByColumn.Find(Column + FDADungeonKit::StepOf(Side));
						const bool bUnderStairs = bStairs && Storey < Room.Cell.Z && Column == ColumnOf(Room.Cell) && Side == Opposite(Room.Turn);
						if ((Neighbour && *Neighbour == RoomIndex) || bUnderStairs)
						{
							continue;
						}
						const FIntVector Edge = EdgeKey(Column, Storey, Side);
						if (DoneEdges.Contains(Edge))
						{
							// The room on the other side put it up. These walls are seen from both sides.
							continue;
						}
						DoneEdges.Add(Edge);
						const FVector Middle = CellMiddle(Column, Storey);
						const double Yaw = YawOf(Opposite(Side));
						if (const bool* bArch = ArchByEdge.Find(Edge))
						{
							AddWayThrough(Middle, Yaw, *bArch);
							continue;
						}
						const bool bTorch = !bStairs && Dressing.WallsPerTorch > 0 && WallCount++ % Dressing.WallsPerTorch == Dressing.WallsPerTorch / 2;
						if (Kit == EDADungeonKitType::BanditHideout)
						{
							AddPalisade(Middle, Yaw, 0.0);
							if (bTorch)
							{
								AddTorch(Middle, Yaw, TorchHeight, PalisadeTorchOffset);
							}
							continue;
						}
						if (Kit == EDADungeonKitType::Barrow && Room.Kind == EDADungeonRoomKind::Crypt && Dressing.bBurialNiches && !bTorch && !Neighbour)
						{
							AddCryptWall(Middle, Yaw);
							continue;
						}
						AddTurned(EDADungeonPiece::Wall, Middle, Yaw, WallPivot);
						if (bTorch)
						{
							AddTorch(Middle, Yaw, Kit == EDADungeonKitType::Barrow && Room.Kind == EDADungeonRoomKind::Corridor ? CorridorTorchHeight : TorchHeight);
						}
						else if (Kit == EDADungeonKitType::RootrotWarren && !bStairs && Roll(RootChance(Dressing.WallRootChance, Room.Kind == EDADungeonRoomKind::Crypt)))
						{
							AddTurned(EDADungeonPiece::WallRoots, Middle, Yaw, FVector(-195.0, 0.0, 0.0));
						}
					}
				}
			}
		}

		/** WallYaw is the way the wall faces. The torch mesh sticks out along its own +Y. */
		void AddTorch(const FVector& Middle, double WallYaw, double Height, double OffWall = 0.0)
		{
			AddTurned(EDADungeonPiece::WallTorch, Middle, WallYaw - 90.0, FVector(0.0, OffWall - 200.0, Height));
		}

		void AddWayThrough(const FVector& Middle, double Yaw, bool bArch)
		{
			if (Kit == EDADungeonKitType::BanditHideout)
			{
				const double HalfWidth = bArch ? WideGateHalfWidth : GateHalfWidth;
				AddPalisade(Middle, Yaw, HalfWidth);
				for (const double Side : { -HalfWidth, HalfWidth })
				{
					AddTurned(EDADungeonPiece::PalisadeLog, Middle, Yaw, FVector(-200.0, Side, 0.0));
				}
				const FVector Beam = Middle + FRotator(0.0, Yaw, 0.0).RotateVector(FVector(-200.0, 0.0, GateBeamHeight));
				AddScaled(EDADungeonPiece::GateBeam, Yaw, Beam, FVector(1.0, HalfWidth / GateHalfWidth, 1.0));
				return;
			}
			if (Kit == EDADungeonKitType::RootrotWarren)
			{
				AddTurned(EDADungeonPiece::Lintel, Middle, Yaw, FVector(-200.0, 0.0, LintelHeight));
				if (!bArch)
				{
					for (const double Side : { -DoorBoulderOffset, DoorBoulderOffset })
					{
						const FVector Spot = Middle + FRotator(0.0, Yaw, 0.0).RotateVector(FVector(-200.0, Side, 0.0));
						AddScaled(EDADungeonPiece::Boulder, 90.0 * Random.RandRange(0, 3), Spot, FVector(1.0, 1.0, DoorBoulderStretch));
					}
				}
				return;
			}
			if (bArch)
			{
				const FVector ArchMiddle = Middle + FVector(0.0, 0.0, FDADungeonKit::VaultHeight);
				AddTurned(EDADungeonPiece::ArchWall, ArchMiddle, Yaw, WallPivot);
				AddTurned(EDADungeonPiece::ArchRib, ArchMiddle, Yaw, WallPivot);
				return;
			}
			AddTurned(EDADungeonPiece::DoorWall, Middle, Yaw, WallPivot);
			AddTurned(EDADungeonPiece::DoorSurround, Middle, Yaw, FVector(-200.0, 0.0, 0.0));
		}

		/** One side of a cell closed with logs, but for a gap in the middle. */
		void AddPalisade(const FVector& Middle, double Yaw, double GapHalfWidth)
		{
			const FRotator Turn(0.0, Yaw, 0.0);
			for (int32 Index = 0; Index < LogsPerWall; ++Index)
			{
				const double Along = (Index - (LogsPerWall - 1) * 0.5) * LogSpacing;
				// Rolled for every log, in a fixed order, so a gate does not change the logs of other walls.
				const double LogYaw = 90.0 * Random.RandRange(0, 3);
				const double Height = 0.01 * Random.RandRange(95, 107);
				if (GapHalfWidth <= 0.0 || FMath::Abs(Along) > GapHalfWidth + LogSpacing * 0.25)
				{
					AddScaled(EDADungeonPiece::PalisadeLog, LogYaw, Middle + Turn.RotateVector(FVector(-200.0, Along, 0.0)), FVector(1.0, 1.0, Height));
				}
			}
		}

		static int32 RootChance(int32 Chance, bool bDen)
		{
			return bDen ? Chance * 2 : Chance;
		}

		/** Roots and stalactites of one cell. None of them is solid. */
		void AddCellRoots(const FVector& Middle, bool bDen)
		{
			const FVector Top = Middle + FVector(0.0, 0.0, FDADungeonKit::StoreyHeight);
			if (Roll(RootChance(Dressing.HangingRootChance, bDen)))
			{
				const FVector Spot = RandomSpot(130);
				Add(EDADungeonPiece::HangingRoots, 45.0 * Random.RandRange(0, 7), Top + Spot);
			}
			else if (Roll(Dressing.StalactiteChance))
			{
				const FVector Spot = RandomSpot(150);
				Add(EDADungeonPiece::Stalactite, 45.0 * Random.RandRange(0, 7), Top + Spot);
			}
			if (Roll(RootChance(Dressing.FloorRootChance, bDen)))
			{
				Add(EDADungeonPiece::FloorRoots, 90.0 * Random.RandRange(0, 3), Middle);
			}
		}

		/** Two rolls in a fixed order: compilers may evaluate the arguments of one call in any order. */
		FVector RandomSpot(int32 Range)
		{
			FVector Spot = FVector::ZeroVector;
			Spot.X = Random.RandRange(-Range, Range);
			Spot.Y = Random.RandRange(-Range, Range);
			return Spot;
		}

		bool HasMarker(int32 RoomIndex, EDADungeonMarkerKind Kind) const
		{
			return Layout.Markers.ContainsByPredicate([RoomIndex, Kind](const FDADungeonMarker& Marker) { return Marker.Room == RoomIndex && Marker.Kind == Kind; });
		}

		/** Players arrive, chests stand and bosses wait in the middle of their rooms. */
		bool IsMiddleFree(int32 RoomIndex) const
		{
			return !HasMarker(RoomIndex, EDADungeonMarkerKind::Entrance) && !HasMarker(RoomIndex, EDADungeonMarkerKind::Treasure)
				&& !HasMarker(RoomIndex, EDADungeonMarkerKind::Boss);
		}

		/** Corner 0 is the lowest X and Y; they go round from there. Inset is measured from both walls. */
		static FVector CornerSpot(const FDADungeonRoom& Room, int32 Index, double Inset)
		{
			const bool bFarX = Index == 1 || Index == 2;
			const bool bFarY = Index >= 2;
			const FVector Corner(Room.Cell.X * FDADungeonKit::CellSize, Room.Cell.Y * FDADungeonKit::CellSize, Room.Cell.Z * FDADungeonKit::StoreyHeight);
			return Corner + FVector(bFarX ? Room.Size.X * FDADungeonKit::CellSize - Inset : Inset, bFarY ? Room.Size.Y * FDADungeonKit::CellSize - Inset : Inset, 0.0);
		}

		bool HasWayInCorner(const FDADungeonRoom& Room, int32 Index) const
		{
			const FVector Middle = CornerSpot(Room, Index, FDADungeonKit::CellSize * 0.5);
			const FIntPoint Column(FMath::FloorToInt32(Middle.X / FDADungeonKit::CellSize), FMath::FloorToInt32(Middle.Y / FDADungeonKit::CellSize));
			for (uint8 Side = 0; Side < 4; ++Side)
			{
				if (ArchByEdge.Contains(EdgeKey(Column, Room.Cell.Z, Side)))
				{
					return true;
				}
			}
			return false;
		}

		void AddCampFurniture(const FDADungeonRoom& Room, int32 RoomIndex)
		{
			const bool bWide = Room.Size.X >= 3 && Room.Size.Y >= 3;
			const bool bBossYard = HasMarker(RoomIndex, EDADungeonMarkerKind::Boss);
			// With tents in all four corners, a fire in the middle of nine cells would leave no way across.
			const bool bRoomForFire = Room.Kind != EDADungeonRoomKind::Crypt || Room.Size.X * Room.Size.Y > 9;
			if (Dressing.bFirepits && bWide && bRoomForFire && IsMiddleFree(RoomIndex))
			{
				Add(EDADungeonPiece::Firepit, 0.0, FDADungeonKit::RoomMiddle(Room));
			}
			if (Room.Size.X < 2 || Room.Size.Y < 2)
			{
				return;
			}
			const int32 TowerCorner = Dressing.bLookoutTower && bBossYard && bWide ? Random.RandRange(0, 3) : INDEX_NONE;
			for (int32 Index = 0; Index < 4; ++Index)
			{
				if (Index == TowerCorner)
				{
					AddTower(CornerSpot(Room, Index, FDADungeonKit::CellSize * 0.5), 90.0 * Index);
				}
				else if (bBossYard && Dressing.bBossBraziers)
				{
					Add(EDADungeonPiece::Brazier, 0.0, CornerSpot(Room, Index, 60.0));
				}
				else if (Room.Kind == EDADungeonRoomKind::Crypt && bWide && !HasWayInCorner(Room, Index) && Roll(Dressing.TentChance))
				{
					AddTent(CornerSpot(Room, Index, TentInset), 90.0 * Random.RandRange(0, 1));
				}
				else if (Roll(Dressing.CampGoodsChance))
				{
					const int32 Pick = Random.RandRange(0, 2);
					Add(Pick == 0 ? EDADungeonPiece::Crate : Pick == 1 ? EDADungeonPiece::Barrel : EDADungeonPiece::Sack,
						90.0 * Random.RandRange(0, 3), CornerSpot(Room, Index, CornerThingInset));
				}
			}
		}

		/** Open at both ends, with the ridge along local X. */
		void AddTent(const FVector& Middle, double Yaw)
		{
			const FQuat Turn = FRotator(0.0, Yaw, 0.0).Quaternion();
			// Tilts the sheet's +Y down from the ridge to the ground.
			const FQuat Slope(FVector::XAxisVector, -FMath::Atan2(TentHeight, TentHalfWidth));
			const FQuat HalfTurn(FVector::ZAxisVector, UE_DOUBLE_PI);
			const FVector Ridge = Middle + FVector(0.0, 0.0, TentHeight);
			Placements.Add({ EDADungeonPiece::TentSheet, FTransform(Turn * Slope, Ridge) });
			Placements.Add({ EDADungeonPiece::TentSheet, FTransform(Turn * HalfTurn * Slope, Ridge) });
			for (const double End : { -TentHalfLength + 5.0, TentHalfLength - 5.0 })
			{
				Add(EDADungeonPiece::TentPole, Yaw, Middle + Turn.RotateVector(FVector(End, 0.0, 0.0)));
			}
		}

		/** Four posts at the corners of a cell, with room to walk below. Yaw 0 puts the ladder on the +X side. */
		void AddTower(const FVector& Middle, double Yaw)
		{
			for (const double X : { -TowerHalfWidth, TowerHalfWidth })
			{
				for (const double Y : { -TowerHalfWidth, TowerHalfWidth })
				{
					AddTurned(EDADungeonPiece::TowerPost, Middle, Yaw, FVector(X, Y, 0.0));
				}
			}
			AddTurned(EDADungeonPiece::TowerDeck, Middle, Yaw, FVector(0.0, 0.0, TowerDeckHeight));
			// No rail where the ladder comes up.
			for (int32 Side = 1; Side < 4; ++Side)
			{
				AddTurned(EDADungeonPiece::TowerRail, Middle, Yaw + 90.0 * Side, FVector(TowerHalfWidth, 0.0, TowerDeckHeight));
			}
			AddTurned(EDADungeonPiece::TowerLadder, Middle, Yaw, FVector(TowerHalfWidth, 80.0, 0.0));
		}

		void AddWarrenFurniture(const FDADungeonRoom& Room, int32 RoomIndex)
		{
			// Rock left standing one cell in from each corner, like a barrow's pillars.
			if (Dressing.bPillars && Room.Size.X >= 4 && Room.Size.Y >= 4)
			{
				for (int32 Index = 0; Index < 4; ++Index)
				{
					Add(EDADungeonPiece::Pillar, 90.0 * Index, CornerSpot(Room, Index, FDADungeonKit::CellSize));
				}
			}
			if (Room.Size.X < 2 || Room.Size.Y < 2)
			{
				return;
			}
			const bool bBraziers = Dressing.bBossBraziers && HasMarker(RoomIndex, EDADungeonMarkerKind::Boss);
			for (int32 Index = 0; Index < 4; ++Index)
			{
				if (bBraziers)
				{
					Add(EDADungeonPiece::Brazier, 0.0, CornerSpot(Room, Index, 60.0));
				}
				else if (Roll(Dressing.BoulderChance))
				{
					Add(EDADungeonPiece::Boulder, 90.0 * Random.RandRange(0, 3), CornerSpot(Room, Index, CornerThingInset));
				}
			}
		}

		void AddCryptWall(const FVector& Middle, double Yaw)
		{
			AddTurned(EDADungeonPiece::CryptWall, Middle, Yaw, WallPivot);
			for (const double Height : NicheHeights)
			{
				const FVector Niche = WallPivot + NicheMiddle + FVector(0.0, 0.0, Height);
				const int32 Pick = Random.RandRange(0, 99);
				if (Pick < Dressing.NicheSkeletonChance)
				{
					AddTurned(Roll(67) ? EDADungeonPiece::SkeletonLying : EDADungeonPiece::SkeletonSprawled, Middle, Yaw, Niche);
				}
				else if (Pick < Dressing.NicheSkeletonChance + Dressing.NicheCoffinChance)
				{
					AddTurned(EDADungeonPiece::Coffin, Middle, Yaw, Niche);
				}
			}
		}

		void AddFurniture(const FDADungeonRoom& Room, int32 RoomIndex)
		{
			const FVector Corner = CellMiddle(ColumnOf(Room.Cell), Room.Cell.Z) - FVector(FDADungeonKit::CellSize * 0.5, FDADungeonKit::CellSize * 0.5, 0.0);
			const FVector2D Extent(Room.Size.X * FDADungeonKit::CellSize, Room.Size.Y * FDADungeonKit::CellSize);

			// Pillars one cell in from each corner, once the room is wide enough to walk around them.
			if (Dressing.bPillars && Room.Size.X >= 4 && Room.Size.Y >= 4)
			{
				for (const double X : { FDADungeonKit::CellSize, Extent.X - FDADungeonKit::CellSize })
				{
					for (const double Y : { FDADungeonKit::CellSize, Extent.Y - FDADungeonKit::CellSize })
					{
						Add(EDADungeonPiece::Pillar, 0.0, Corner + FVector(X, Y, 0.0));
					}
				}
			}

			const bool bMarked = Layout.Markers.ContainsByPredicate([RoomIndex](const FDADungeonMarker& Marker)
			{
				return Marker.Room == RoomIndex && Marker.Kind != EDADungeonMarkerKind::Enemies;
			});
			const bool bBraziers = Dressing.bBossBraziers && Layout.Markers.ContainsByPredicate([RoomIndex](const FDADungeonMarker& Marker)
			{
				return Marker.Room == RoomIndex && Marker.Kind == EDADungeonMarkerKind::Boss;
			});
			if (Dressing.bFloorCoffins && Room.Kind == EDADungeonRoomKind::Crypt && !bMarked && Room.Size.X >= 3 && Room.Size.Y >= 3)
			{
				Add(EDADungeonPiece::Coffin, 90.0 * Random.RandRange(0, 1), Corner + FVector(Extent.X * 0.5, Extent.Y * 0.5, 0.0));
			}

			// Bones and rubble have no collision, so only the braziers must stay clear of a doorway in a corner cell.
			const double CornerInset = bBraziers ? 60.0 : 95.0;
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const bool bFarX = Index == 1 || Index == 2;
				const bool bFarY = Index >= 2;
				const FVector Spot = Corner + FVector(bFarX ? Extent.X - CornerInset : CornerInset, bFarY ? Extent.Y - CornerInset : CornerInset, 0.0);
				const int32 Pick = Random.RandRange(0, 99);
				if (bBraziers)
				{
					Add(EDADungeonPiece::Brazier, 0.0, Spot);
				}
				else if (Pick < Dressing.CornerSkeletonChance)
				{
					Add(EDADungeonPiece::SkeletonSitting, 90.0 * Index, Spot);
				}
				else if (Pick < Dressing.CornerSkeletonChance + Dressing.CornerRubbleChance)
				{
					Add(EDADungeonPiece::Rubble, 90.0 * Random.RandRange(0, 3), Spot);
				}
			}
		}

		bool Roll(int32 Chance)
		{
			return Random.RandRange(0, 99) < Chance;
		}

		const FDADungeonLayout& Layout;
		const FDADungeonDressing& Dressing;
		const EDADungeonKitType Kit;
		FRandomStream Random;
		TMap<FIntPoint, int32> RoomByColumn;
		/** Every door; the value is whether it is an arch. */
		TMap<FIntVector, bool> ArchByEdge;
		TSet<FIntVector> DoneEdges;
		TArray<FDADungeonPlacement> Placements;
	};
}

FIntPoint FDADungeonKit::StepOf(uint8 Turn)
{
	switch (Turn % 4)
	{
	case 0: return FIntPoint(1, 0);
	case 1: return FIntPoint(0, 1);
	case 2: return FIntPoint(-1, 0);
	default: return FIntPoint(0, -1);
	}
}

EDADungeonLayoutResult FDADungeonKit::Validate(const FDADungeonLayout& Layout)
{
	using namespace DADungeonKitPrivate;
	if (Layout.Rooms.IsEmpty())
	{
		return EDADungeonLayoutResult::NoRooms;
	}
	if (Layout.Rooms.Num() > MaxRooms)
	{
		return EDADungeonLayoutResult::TooManyRooms;
	}

	TMap<FIntPoint, int32> RoomByColumn;
	for (int32 Index = 0; Index < Layout.Rooms.Num(); ++Index)
	{
		const FDADungeonRoom& Room = Layout.Rooms[Index];
		if (Room.Turn > 3)
		{
			return EDADungeonLayoutResult::BadRoomSize;
		}
		if (Room.Kind != EDADungeonRoomKind::Stairs)
		{
			const int32 Across = Room.Turn % 2 == 0 ? Room.Size.Y : Room.Size.X;
			if (Room.Size.X < 1 || Room.Size.Y < 1 || Room.Size.X > MaxRoomSize || Room.Size.Y > MaxRoomSize
				|| (Room.Kind == EDADungeonRoomKind::Corridor && Across != 1))
			{
				return EDADungeonLayoutResult::BadRoomSize;
			}
		}
		for (const FIntPoint& Column : ColumnsOf(Room))
		{
			if (RoomByColumn.Contains(Column))
			{
				return EDADungeonLayoutResult::RoomsOverlap;
			}
			RoomByColumn.Add(Column, Index);
		}
	}

	TArray<TArray<int32>> Links;
	Links.SetNum(Layout.Rooms.Num());
	TSet<FIntVector> Edges;
	for (const FDADungeonDoor& Door : Layout.Doors)
	{
		const FIntPoint Column = ColumnOf(Door.Cell);
		const int32* From = RoomByColumn.Find(Column);
		if (!From || Door.Side > 3 || !CanHaveDoor(Layout.Rooms[*From], Column, Door.Cell.Z, Door.Side))
		{
			return EDADungeonLayoutResult::BadDoor;
		}
		const FIntVector Edge = EdgeKey(Column, Door.Cell.Z, Door.Side);
		if (Edges.Contains(Edge))
		{
			return EDADungeonLayoutResult::BadDoor;
		}
		Edges.Add(Edge);

		const FIntPoint NextColumn = Column + StepOf(Door.Side);
		const int32* To = RoomByColumn.Find(NextColumn);
		if (!To)
		{
			continue;
		}
		if (*To == *From)
		{
			return EDADungeonLayoutResult::BadDoor;
		}
		const FDADungeonRoom& Next = Layout.Rooms[*To];
		if (!CanHaveDoor(Next, NextColumn, Door.Cell.Z, Opposite(Door.Side)))
		{
			return Next.Kind == EDADungeonRoomKind::Stairs ? EDADungeonLayoutResult::BadDoor : EDADungeonLayoutResult::StoreysDiffer;
		}
		Links[*From].Add(*To);
		Links[*To].Add(*From);
	}

	for (const FDADungeonMarker& Marker : Layout.Markers)
	{
		if (!Layout.Rooms.IsValidIndex(Marker.Room))
		{
			return EDADungeonLayoutResult::BadMarker;
		}
	}

	TSet<int32> Reached;
	TArray<int32> Open;
	Reached.Add(0);
	Open.Add(0);
	while (Open.Num() > 0)
	{
		const int32 Current = Open.Pop();
		for (const int32 Next : Links[Current])
		{
			if (!Reached.Contains(Next))
			{
				Reached.Add(Next);
				Open.Add(Next);
			}
		}
	}
	return Reached.Num() == Layout.Rooms.Num() ? EDADungeonLayoutResult::Ok : EDADungeonLayoutResult::NotConnected;
}

FDADungeonDressing FDADungeonDressing::BanditHideout()
{
	FDADungeonDressing Dressing;
	Dressing.WallsPerTorch = 4;
	return Dressing;
}

FDADungeonDressing FDADungeonDressing::RootrotWarren()
{
	FDADungeonDressing Dressing;
	Dressing.WallsPerTorch = 5;
	Dressing.TorchBrightness = 0.6f;
	Dressing.bBossBraziers = false;
	return Dressing;
}

TArray<FDADungeonPlacement> FDADungeonKit::Assemble(const FDADungeonLayout& Layout, const FDADungeonDressing& Dressing, EDADungeonKitType Kit)
{
	if (Validate(Layout) != EDADungeonLayoutResult::Ok)
	{
		return {};
	}
	return DADungeonKitPrivate::FAssembler(Layout, Dressing, Kit).Run();
}

FVector FDADungeonKit::RoomMiddle(const FDADungeonRoom& Room)
{
	using namespace DADungeonKitPrivate;
	const FVector First = CellMiddle(ColumnOf(Room.Cell), Room.Cell.Z);
	if (Room.Kind == EDADungeonRoomKind::Stairs)
	{
		const FIntPoint Step = StepOf(Room.Turn);
		return First - FVector(Step.X, Step.Y, 0.0) * (CellSize * 0.5);
	}
	return First + FVector((Room.Size.X - 1) * CellSize * 0.5, (Room.Size.Y - 1) * CellSize * 0.5, 0.0);
}

FBox FDADungeonKit::BoundsOf(const FDADungeonLayout& Layout)
{
	using namespace DADungeonKitPrivate;
	const FVector HalfCell(CellSize * 0.5, CellSize * 0.5, 0.0);
	FBox Bounds(ForceInit);
	for (const FDADungeonRoom& Room : Layout.Rooms)
	{
		const int32 Lowest = Room.Kind == EDADungeonRoomKind::Stairs ? Room.Cell.Z - 1 : Room.Cell.Z;
		for (const FIntPoint& Column : ColumnsOf(Room))
		{
			Bounds += CellMiddle(Column, Lowest) - HalfCell;
			Bounds += CellMiddle(Column, Room.Cell.Z + 1) + HalfCell;
		}
	}
	return Bounds;
}

TArray<FDADungeonWayOut> FDADungeonKit::FindWaysOut(const FDADungeonLayout& Layout)
{
	using namespace DADungeonKitPrivate;
	TArray<FDADungeonWayOut> Ways;
	if (Validate(Layout) != EDADungeonLayoutResult::Ok)
	{
		return Ways;
	}
	TSet<FIntPoint> Columns;
	for (const FDADungeonRoom& Room : Layout.Rooms)
	{
		Columns.Append(ColumnsOf(Room));
	}
	const auto At = [](const FIntPoint& Column, int32 Storey, uint8 Side)
	{
		const FIntPoint Step = StepOf(Side);
		return FTransform(FRotator(0.0, YawOf(Opposite(Side)), 0.0), CellMiddle(Column, Storey) + FVector(Step.X, Step.Y, 0.0) * (CellSize * 0.5));
	};

	for (const FDADungeonDoor& Door : Layout.Doors)
	{
		const FIntPoint Column = ColumnOf(Door.Cell);
		if (!Columns.Contains(Column + StepOf(Door.Side)))
		{
			Ways.Add({ At(Column, Door.Cell.Z, Door.Side), true });
		}
	}
	if (Ways.Num() > 0)
	{
		return Ways;
	}

	const FDADungeonMarker* Entrance = Layout.Markers.FindByPredicate([](const FDADungeonMarker& Marker) { return Marker.Kind == EDADungeonMarkerKind::Entrance; });
	const FDADungeonRoom& Room = Layout.Rooms[Entrance ? Entrance->Room : 0];
	// The free wall nearest the middle of the room. Every door has a room behind it here, so a side without one is solid.
	const FVector Middle = RoomMiddle(Room);
	FDADungeonWayOut Best;
	double BestDistance = TNumericLimits<double>::Max();
	for (const FIntPoint& Column : ColumnsOf(Room))
	{
		for (uint8 Side = 0; Side < 4; ++Side)
		{
			if (Columns.Contains(Column + StepOf(Side)) || !CanHaveDoor(Room, Column, Room.Cell.Z, Side))
			{
				continue;
			}
			const FTransform Transform = At(Column, Room.Cell.Z, Side);
			const double Distance = FVector::DistSquared(Transform.GetLocation(), Middle);
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				Best.Transform = Transform;
			}
		}
	}
	if (BestDistance < TNumericLimits<double>::Max())
	{
		Ways.Add(Best);
	}
	return Ways;
}

bool FDADungeonKit::GetFlame(EDADungeonPiece Piece, FVector& OutFlame)
{
	switch (Piece)
	{
	case EDADungeonPiece::WallTorch:
		OutFlame = FVector(0.0, 45.0, 65.0);
		return true;
	case EDADungeonPiece::Brazier:
		OutFlame = FVector(0.0, 0.0, 160.0);
		return true;
	case EDADungeonPiece::Firepit:
		OutFlame = FVector(0.0, 0.0, 80.0);
		return true;
	default:
		return false;
	}
}

void FDADungeonKit::GetPlaceholder(EDADungeonPiece Piece, TArray<FBox>& OutBoxes)
{
	const auto Box = [&OutBoxes](double MinX, double MinY, double MinZ, double MaxX, double MaxY, double MaxZ)
	{
		OutBoxes.Add(FBox(FVector(MinX, MinY, MinZ), FVector(MaxX, MaxY, MaxZ)));
	};
	OutBoxes.Reset();
	switch (Piece)
	{
	case EDADungeonPiece::Floor:
		Box(-200, -200, -13, 200, 200, 5);
		break;
	case EDADungeonPiece::Ceiling:
		Box(0, -400, 0, 400, 0, 10);
		break;
	case EDADungeonPiece::Wall:
		Box(-5, -400, 0, 5, 0, 400);
		break;
	case EDADungeonPiece::CryptWall:
		// Back of the recess, then the stone below, between and above the two niches.
		Box(-110, -400, 0, -100, 0, 400);
		Box(-100, -400, 0, 0, 0, 69);
		Box(-100, -400, 221, 0, 0, 241);
		Box(-100, -400, 380, 0, 0, 400);
		break;
	case EDADungeonPiece::DoorWall:
		Box(-5, -400, 0, 5, -290, 400);
		Box(-5, -110, 0, 5, 0, 400);
		Box(-5, -290, 310, 5, -110, 400);
		break;
	case EDADungeonPiece::DoorSurround:
		Box(-35, -115, 0, 35, -90, 331);
		Box(-35, 90, 0, 35, 115, 331);
		Box(-35, -90, 305, 35, 90, 331);
		break;
	case EDADungeonPiece::ArchWall:
		Box(-5, -400, 0, 5, -360, 200);
		Box(-5, -40, 0, 5, 0, 200);
		Box(-5, -360, 180, 5, -40, 200);
		break;
	case EDADungeonPiece::ArchRib:
		Box(-20, -386, 0, 20, -360, 185);
		Box(-20, -40, 0, 20, -15, 185);
		Box(-20, -360, 165, 20, -40, 185);
		break;
	case EDADungeonPiece::Vault:
		Box(0, -377, 168, 400, -23, 178);
		break;
	case EDADungeonPiece::VaultLedge:
		Box(0, -400, -39, 35, 0, 1);
		break;
	case EDADungeonPiece::Stairs:
		// Ten steps of 20 cm, low enough to walk up.
		for (int32 Step = 0; Step < 10; ++Step)
		{
			Box(-40.0 * (Step + 1), -400, 0, -40.0 * Step, 0, 20.0 * (Step + 1));
		}
		break;
	case EDADungeonPiece::Pillar:
		Box(-30, -30, 0, 30, 30, 400);
		break;
	case EDADungeonPiece::WallTorch:
		Box(-11, -1, -31, 11, 44, 55);
		break;
	case EDADungeonPiece::Brazier:
		Box(-27, -27, 0, 27, 27, 136);
		break;
	case EDADungeonPiece::Coffin:
		Box(-43, -100, 0, 43, 100, 52);
		break;
	case EDADungeonPiece::SkeletonLying:
		Box(-50, -101, 0, 50, 99, 29);
		break;
	case EDADungeonPiece::SkeletonSprawled:
		Box(-35, -104, 0, 45, 111, 23);
		break;
	case EDADungeonPiece::SkeletonSitting:
		Box(-50, -30, 0, 50, 78, 81);
		break;
	case EDADungeonPiece::Rubble:
		Box(-85, -72, 0, 96, 73, 20);
		break;
	case EDADungeonPiece::PalisadeLog:
		// Wider than their spacing, so no light shows between two of them.
		Box(-23, -23, 0, 23, 23, 420);
		break;
	case EDADungeonPiece::GateBeam:
		Box(-20, -150, 0, 20, 150, 38);
		break;
	case EDADungeonPiece::TentSheet:
		Box(-115, 0, -3, 115, 222, 3);
		break;
	case EDADungeonPiece::TentPole:
		Box(-5, -5, 0, 5, 5, 205);
		break;
	case EDADungeonPiece::Firepit:
		Box(-70, -70, 0, 70, 70, 36);
		break;
	case EDADungeonPiece::Crate:
		Box(-53, -28, 0, 53, 28, 56);
		break;
	case EDADungeonPiece::Barrel:
		Box(-40, -40, 0, 40, 40, 102);
		break;
	case EDADungeonPiece::Sack:
		Box(-30, -20, 0, 30, 20, 91);
		break;
	case EDADungeonPiece::TowerPost:
		Box(-20, -20, 0, 20, 20, 600);
		break;
	case EDADungeonPiece::TowerDeck:
		Box(-180, -180, -18, 180, 180, 12);
		break;
	case EDADungeonPiece::TowerRail:
		Box(-8, -150, 0, 8, 150, 110);
		break;
	case EDADungeonPiece::TowerLadder:
		Box(-5, -36, 0, 5, 36, 450);
		break;
	case EDADungeonPiece::Lintel:
		Box(-20, -200, 0, 20, 200, 100);
		break;
	case EDADungeonPiece::Boulder:
		Box(-60, -60, 0, 60, 60, 140);
		break;
	case EDADungeonPiece::HangingRoots:
		Box(-42, -11, -199, 20, 11, 0);
		break;
	case EDADungeonPiece::WallRoots:
		Box(0, -187, 3, 36, 199, 334);
		break;
	case EDADungeonPiece::FloorRoots:
		Box(-70, -167, -13, 34, 164, 23);
		break;
	case EDADungeonPiece::Stalactite:
		Box(-10, -13, -166, 16, 13, 1);
		break;
	default:
		break;
	}
}
