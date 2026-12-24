// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the barrow kit: layout rules, the planner, and where the meshes end up. No world, no assets.
// Run: Automation RunTests DA.Encounters.Dungeon

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dungeon/DADungeonKit.h"
#include "Dungeon/DADungeonPlanner.h"
#include "Dungeon/DADungeonSettings.h"

namespace DADungeonTests
{
	FDADungeonRoom MakeRoom(EDADungeonRoomKind Kind, int32 X, int32 Y, int32 Z, int32 SizeX, int32 SizeY, uint8 Turn = 0)
	{
		FDADungeonRoom Room;
		Room.Kind = Kind;
		Room.Cell = FIntVector(X, Y, Z);
		Room.Size = FIntPoint(SizeX, SizeY);
		Room.Turn = Turn;
		return Room;
	}

	FDADungeonDoor MakeDoor(int32 X, int32 Y, int32 Z, uint8 Side, bool bArch = false)
	{
		FDADungeonDoor Door;
		Door.Cell = FIntVector(X, Y, Z);
		Door.Side = Side;
		Door.bArch = bArch;
		return Door;
	}

	/** A chamber, a flight of stairs down along +X, and a crypt at the bottom. */
	FDADungeonLayout MakeTwoStoreys()
	{
		FDADungeonLayout Layout;
		Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Chamber, 0, 0, 0, 2, 2));
		Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Stairs, 2, 0, 0, 1, 1, 0));
		Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Crypt, 4, 0, -1, 3, 3));
		Layout.Doors.Add(MakeDoor(1, 0, 0, 0, true));
		Layout.Doors.Add(MakeDoor(3, 0, -1, 0, true));
		return Layout;
	}

	int32 CountOf(const TArray<FDADungeonPlacement>& Placements, EDADungeonPiece Piece)
	{
		int32 Count = 0;
		for (const FDADungeonPlacement& Placement : Placements)
		{
			Count += Placement.Piece == Piece ? 1 : 0;
		}
		return Count;
	}

	/** Box around all of a piece, where it stands in the dungeon. */
	FBox BoundsOf(const FDADungeonPlacement& Placement)
	{
		TArray<FBox> Boxes;
		FDADungeonKit::GetPlaceholder(Placement.Piece, Boxes);
		FBox Bounds(ForceInit);
		for (const FBox& Box : Boxes)
		{
			Bounds += Box.TransformBy(Placement.Transform);
		}
		return Bounds;
	}

	bool HasPieceAt(const TArray<FDADungeonPlacement>& Placements, EDADungeonPiece Piece, const FVector& Min, const FVector& Max, double Tolerance = 1.0)
	{
		return Placements.ContainsByPredicate([&](const FDADungeonPlacement& Placement)
		{
			if (Placement.Piece != Piece)
			{
				return false;
			}
			const FBox Bounds = BoundsOf(Placement);
			return Bounds.Min.Equals(Min, Tolerance) && Bounds.Max.Equals(Max, Tolerance);
		});
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonKitCompleteTest, "DA.Encounters.Dungeon.Kit.EveryPieceHasMeshAndPlaceholder", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDADungeonKitCompleteTest::RunTest(const FString& Parameters)
{
	const UDADungeonSettings* Settings = GetDefault<UDADungeonSettings>();
	for (int32 Index = 0; Index < static_cast<int32>(EDADungeonPiece::Count); ++Index)
	{
		const EDADungeonPiece Piece = static_cast<EDADungeonPiece>(Index);
		bool bHasMesh = false;
		for (const EDADungeonKitType Kit : { EDADungeonKitType::Barrow, EDADungeonKitType::BanditHideout, EDADungeonKitType::RootrotWarren })
		{
			const FDADungeonMesh* Entry = Settings->FindMesh(Piece, Kit);
			bHasMesh |= Entry && !Entry->Mesh.IsNull();
		}
		TestTrue(FString::Printf(TEXT("Piece %d has a mesh in a kit"), Index), bHasMesh);
		TArray<FBox> Boxes;
		FDADungeonKit::GetPlaceholder(Piece, Boxes);
		TestTrue(FString::Printf(TEXT("Piece %d has a placeholder"), Index), Boxes.Num() > 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonWallsTest, "DA.Encounters.Dungeon.Kit.OneRoomIsClosed", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDADungeonWallsTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonTests;
	FDADungeonLayout Layout;
	Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Chamber, 0, 0, 0, 1, 1));
	TArray<FDADungeonPlacement> Placements = FDADungeonKit::Assemble(Layout);
	TestEqual(TEXT("One floor"), CountOf(Placements, EDADungeonPiece::Floor), 1);
	TestEqual(TEXT("One ceiling"), CountOf(Placements, EDADungeonPiece::Ceiling), 1);
	TestEqual(TEXT("Four walls"), CountOf(Placements, EDADungeonPiece::Wall), 4);
	TestTrue(TEXT("Floor fills the cell"), HasPieceAt(Placements, EDADungeonPiece::Floor, FVector(0, 0, -13), FVector(400, 400, 5)));
	TestTrue(TEXT("Ceiling covers the cell"), HasPieceAt(Placements, EDADungeonPiece::Ceiling, FVector(0, 0, 400), FVector(400, 400, 410)));
	TestTrue(TEXT("Wall on +X"), HasPieceAt(Placements, EDADungeonPiece::Wall, FVector(395, 0, 0), FVector(405, 400, 400)));
	TestTrue(TEXT("Wall on +Y"), HasPieceAt(Placements, EDADungeonPiece::Wall, FVector(0, 395, 0), FVector(400, 405, 400)));
	TestTrue(TEXT("Wall on -X"), HasPieceAt(Placements, EDADungeonPiece::Wall, FVector(-5, 0, 0), FVector(5, 400, 400)));
	TestTrue(TEXT("Wall on -Y"), HasPieceAt(Placements, EDADungeonPiece::Wall, FVector(0, -5, 0), FVector(400, 5, 400)));
	for (const FDADungeonPlacement& Placement : Placements)
	{
		TestTrue(TEXT("Pieces keep their own size"), Placement.Transform.GetScale3D().Equals(FVector::OneVector));
		if (Placement.Piece == EDADungeonPiece::Wall)
		{
			const FVector Inwards = Placement.Transform.TransformVector(FVector(1, 0, 0));
			const FVector Middle = Placement.Transform.TransformPosition(FVector(0, -200, 0));
			TestTrue(TEXT("Walls face the room"), (Middle + Inwards * 200.0).Equals(FVector(200, 200, 0), 1.0));
		}
		if (Placement.Piece == EDADungeonPiece::WallTorch)
		{
			const FBox Bounds = BoundsOf(Placement);
			TestTrue(TEXT("Torches hang inside the room"), Bounds.Min.X > -2.0 && Bounds.Min.Y > -2.0 && Bounds.Max.X < 402.0 && Bounds.Max.Y < 402.0);
		}
	}
	TestEqual(TEXT("One torch"), CountOf(Placements, EDADungeonPiece::WallTorch), 1);

	Layout.Doors.Add(MakeDoor(0, 0, 0, 2));
	Placements = FDADungeonKit::Assemble(Layout);
	TestEqual(TEXT("A door takes the place of a wall"), CountOf(Placements, EDADungeonPiece::Wall), 3);
	TestTrue(TEXT("...in the same spot"), HasPieceAt(Placements, EDADungeonPiece::DoorWall, FVector(-5, 0, 0), FVector(5, 400, 400)));
	TestTrue(TEXT("...with its surround in the middle"), HasPieceAt(Placements, EDADungeonPiece::DoorSurround, FVector(-35, 85, 0), FVector(35, 315, 331)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonSharedWallTest, "DA.Encounters.Dungeon.Kit.RoomsShareOneWall", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDADungeonSharedWallTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonTests;
	FDADungeonLayout Layout;
	Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Chamber, 0, 0, 0, 1, 2));
	Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Crypt, 1, 0, 0, 1, 2));
	Layout.Doors.Add(MakeDoor(0, 0, 0, 0));
	const TArray<FDADungeonPlacement> Placements = FDADungeonKit::Assemble(Layout);
	const int32 Walls = CountOf(Placements, EDADungeonPiece::Wall) + CountOf(Placements, EDADungeonPiece::CryptWall) + CountOf(Placements, EDADungeonPiece::DoorWall);
	TestEqual(TEXT("Eight outer sides and two shared"), Walls, 10);
	TestEqual(TEXT("One doorway, not one from each room"), CountOf(Placements, EDADungeonPiece::DoorWall), 1);
	for (const FDADungeonPlacement& Placement : Placements)
	{
		if (Placement.Piece == EDADungeonPiece::CryptWall)
		{
			const FVector InRock = Placement.Transform.TransformPosition(FVector(-60, -200, 100));
			TestFalse(TEXT("Burial niches never cut into a room"), InRock.X > 0.0 && InRock.X < 800.0 && InRock.Y > 0.0 && InRock.Y < 800.0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonStairsTest, "DA.Encounters.Dungeon.Kit.StairsJoinStoreys", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDADungeonStairsTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonTests;
	FDADungeonLayout Layout = MakeTwoStoreys();
	TestTrue(TEXT("Layout is good"), FDADungeonKit::Validate(Layout) == EDADungeonLayoutResult::Ok);
	const TArray<FDADungeonPlacement> Placements = FDADungeonKit::Assemble(Layout);
	TestEqual(TEXT("Two half flights"), CountOf(Placements, EDADungeonPiece::Stairs), 2);
	TestTrue(TEXT("Upper half"), HasPieceAt(Placements, EDADungeonPiece::Stairs, FVector(800, 0, -200), FVector(1200, 400, 0)));
	TestTrue(TEXT("Lower half"), HasPieceAt(Placements, EDADungeonPiece::Stairs, FVector(1200, 0, -400), FVector(1600, 400, -200)));
	for (const FDADungeonPlacement& Placement : Placements)
	{
		if (Placement.Piece == EDADungeonPiece::Stairs)
		{
			// The mesh climbs towards its own -X; these stairs go down towards +X.
			TestTrue(TEXT("Stairs go down the right way"), Placement.Transform.TransformVector(FVector(1, 0, 0)).Equals(FVector(1, 0, 0), 0.01));
		}
	}
	TestTrue(TEXT("Arch at the top"), HasPieceAt(Placements, EDADungeonPiece::ArchWall, FVector(795, 0, 200), FVector(805, 400, 400)));
	TestTrue(TEXT("Arch at the bottom"), HasPieceAt(Placements, EDADungeonPiece::ArchWall, FVector(1595, 0, -200), FVector(1605, 400, 0)));
	TestTrue(TEXT("Closed above the bottom arch"), HasPieceAt(Placements, EDADungeonPiece::Wall, FVector(1595, 0, 0), FVector(1605, 400, 400)));

	// The same flight turned each way still starts at the upper floor and ends at the lower one.
	for (uint8 Turn = 0; Turn < 4; ++Turn)
	{
		FDADungeonLayout Alone;
		Alone.Rooms.Add(MakeRoom(EDADungeonRoomKind::Stairs, 0, 0, 0, 1, 1, Turn));
		const FIntPoint Step = FDADungeonKit::StepOf(Turn);
		const FVector Low(Step.X * 400.0, Step.Y * 400.0, -400.0);
		const TArray<FDADungeonPlacement> Flight = FDADungeonKit::Assemble(Alone);
		TestTrue(TEXT("Top"), HasPieceAt(Flight, EDADungeonPiece::Stairs, FVector(0, 0, -200), FVector(400, 400, 0)));
		TestTrue(TEXT("Bottom"), HasPieceAt(Flight, EDADungeonPiece::Stairs, Low, Low + FVector(400, 400, 200)));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonCorridorTest, "DA.Encounters.Dungeon.Kit.CorridorsAreVaulted", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDADungeonCorridorTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonTests;
	FDADungeonLayout Layout;
	Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Corridor, 0, 0, 0, 1, 3, 1));
	TArray<FDADungeonPlacement> Placements = FDADungeonKit::Assemble(Layout);
	TestEqual(TEXT("A vault on every cell"), CountOf(Placements, EDADungeonPiece::Vault), 3);
	TestEqual(TEXT("Ledges on both sides"), CountOf(Placements, EDADungeonPiece::VaultLedge), 6);
	TestTrue(TEXT("The vault runs along the corridor"), HasPieceAt(Placements, EDADungeonPiece::Vault, FVector(23, 0, 368), FVector(377, 400, 378)));
	TestTrue(TEXT("Ledge on the -X wall"), HasPieceAt(Placements, EDADungeonPiece::VaultLedge, FVector(0, 0, 161), FVector(35, 400, 201)));
	TestTrue(TEXT("Ledge on the +X wall"), HasPieceAt(Placements, EDADungeonPiece::VaultLedge, FVector(365, 0, 161), FVector(400, 400, 201)));

	Layout.Doors.Add(MakeDoor(0, 1, 0, 0, true));
	Placements = FDADungeonKit::Assemble(Layout);
	TestEqual(TEXT("No vault across a side arch"), CountOf(Placements, EDADungeonPiece::Vault), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonDressingTest, "DA.Encounters.Dungeon.Kit.DressingCanBeSwitchedOff", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDADungeonDressingTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonTests;
	const FDADungeonLayout Layout = FDADungeonPlanner::Plan(7, FDADungeonRules());
	FDADungeonDressing Bare;
	Bare.WallsPerTorch = 0;
	Bare.bStairTorches = Bare.bBossBraziers = Bare.bVaultedCorridors = Bare.bPillars = Bare.bBurialNiches = Bare.bFloorCoffins = false;
	Bare.NicheSkeletonChance = Bare.NicheCoffinChance = Bare.CornerRubbleChance = Bare.CornerSkeletonChance = 0;
	const TArray<FDADungeonPlacement> Dressed = FDADungeonKit::Assemble(Layout);
	const TArray<FDADungeonPlacement> Empty = FDADungeonKit::Assemble(Layout, Bare);
	for (const EDADungeonPiece Piece : { EDADungeonPiece::CryptWall, EDADungeonPiece::Vault, EDADungeonPiece::VaultLedge, EDADungeonPiece::Pillar, EDADungeonPiece::WallTorch,
		EDADungeonPiece::Brazier, EDADungeonPiece::Coffin, EDADungeonPiece::SkeletonLying, EDADungeonPiece::SkeletonSprawled, EDADungeonPiece::SkeletonSitting, EDADungeonPiece::Rubble })
	{
		TestTrue(FString::Printf(TEXT("Piece %d is there by default"), static_cast<int32>(Piece)), CountOf(Dressed, Piece) > 0);
		TestEqual(FString::Printf(TEXT("Piece %d can be switched off"), static_cast<int32>(Piece)), CountOf(Empty, Piece), 0);
	}
	const auto WallsIn = [](const TArray<FDADungeonPlacement>& Placements) { return CountOf(Placements, EDADungeonPiece::Wall) + CountOf(Placements, EDADungeonPiece::CryptWall); };
	TestEqual(TEXT("The walls still close"), WallsIn(Empty), WallsIn(Dressed));
	Bare.WallsPerTorch = 1;
	FDADungeonLayout Cell;
	Cell.Rooms.Add(MakeRoom(EDADungeonRoomKind::Chamber, 0, 0, 0, 1, 1));
	TestEqual(TEXT("A torch on every wall"), CountOf(FDADungeonKit::Assemble(Cell, Bare), EDADungeonPiece::WallTorch), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonValidateTest, "DA.Encounters.Dungeon.Layout.BadLayoutsAreRefused", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDADungeonValidateTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonTests;
	const auto Check = [this](const TCHAR* What, const FDADungeonLayout& Layout, EDADungeonLayoutResult Expected)
	{
		TestTrue(What, FDADungeonKit::Validate(Layout) == Expected);
		TestTrue(TEXT("Only good layouts are built"), FDADungeonKit::Assemble(Layout).IsEmpty() == (Expected != EDADungeonLayoutResult::Ok));
	};
	Check(TEXT("Empty"), FDADungeonLayout(), EDADungeonLayoutResult::NoRooms);

	FDADungeonLayout Layout = MakeTwoStoreys();
	Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Chamber, 5, 1, 3, 1, 1));
	Check(TEXT("One room above another"), Layout, EDADungeonLayoutResult::RoomsOverlap);

	Layout = MakeTwoStoreys();
	Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Chamber, 20, 20, 0, 1, 1));
	Check(TEXT("A room with no way in"), Layout, EDADungeonLayoutResult::NotConnected);

	Layout = MakeTwoStoreys();
	Layout.Rooms[0].Size = FIntPoint(0, 2);
	Check(TEXT("No width"), Layout, EDADungeonLayoutResult::BadRoomSize);
	Layout.Rooms[0].Size = FIntPoint(FDADungeonKit::MaxRoomSize + 1, 2);
	Check(TEXT("Too wide"), Layout, EDADungeonLayoutResult::BadRoomSize);

	Layout = MakeTwoStoreys();
	Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Corridor, 0, 5, 0, 2, 2));
	Check(TEXT("Corridor two cells wide"), Layout, EDADungeonLayoutResult::BadRoomSize);

	Layout = MakeTwoStoreys();
	Layout.Doors.Add(MakeDoor(0, 0, 0, 0));
	Check(TEXT("Door in the middle of a room"), Layout, EDADungeonLayoutResult::BadDoor);

	Layout = MakeTwoStoreys();
	Layout.Doors.Add(MakeDoor(2, 0, 0, 2));
	Check(TEXT("The same door from the other side"), Layout, EDADungeonLayoutResult::BadDoor);

	Layout = MakeTwoStoreys();
	Layout.Doors.Add(MakeDoor(2, 0, 0, 1));
	Check(TEXT("Door halfway down the stairs"), Layout, EDADungeonLayoutResult::BadDoor);

	Layout = FDADungeonLayout();
	Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Chamber, 0, 0, 0, 1, 1));
	Layout.Rooms.Add(MakeRoom(EDADungeonRoomKind::Chamber, 1, 0, -1, 1, 1));
	Layout.Doors.Add(MakeDoor(0, 0, 0, 0));
	Check(TEXT("Door onto another storey"), Layout, EDADungeonLayoutResult::StoreysDiffer);

	Layout = MakeTwoStoreys();
	FDADungeonMarker Marker;
	Marker.Room = 3;
	Layout.Markers.Add(Marker);
	Check(TEXT("Marker in no room"), Layout, EDADungeonLayoutResult::BadMarker);
	Check(TEXT("Good layout"), MakeTwoStoreys(), EDADungeonLayoutResult::Ok);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonPlannerTest, "DA.Encounters.Dungeon.Planner.EverySeedWorks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDADungeonPlannerTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonTests;
	for (int32 Seed = 0; Seed < 300; ++Seed)
	{
		FDADungeonRules Rules;
		Rules.bOpenEntrance = Seed % 2 == 0;
		if (Seed % 3 == 0)
		{
			Rules.MainRooms = 16;
			Rules.SideRooms = 8;
			Rules.StairFlights = 8;
			Rules.MinRoomSize = Seed % 9 == 0 ? 6 : 1;
			Rules.MaxRoomSize = 8;
			Rules.BossRoomSize = 8;
			Rules.MaxSideRoomSize = Seed % 9 == 0 ? 8 : 1;
		}
		const FDADungeonLayout Layout = FDADungeonPlanner::Plan(Seed, Rules);
		const FString Name = FString::Printf(TEXT("Seed %d: "), Seed);
		TestTrue(Name + TEXT("good layout"), FDADungeonKit::Validate(Layout) == EDADungeonLayoutResult::Ok);
		TestTrue(Name + TEXT("same again"), Layout == FDADungeonPlanner::Plan(Seed, Rules));

		int32 Entrances = 0, Bosses = 0, Treasures = 0, Flights = 0;
		for (const FDADungeonMarker& Marker : Layout.Markers)
		{
			Entrances += Marker.Kind == EDADungeonMarkerKind::Entrance ? 1 : 0;
			Bosses += Marker.Kind == EDADungeonMarkerKind::Boss ? 1 : 0;
			Treasures += Marker.Kind == EDADungeonMarkerKind::Treasure ? 1 : 0;
		}
		for (const FDADungeonRoom& Room : Layout.Rooms)
		{
			Flights += Room.Kind == EDADungeonRoomKind::Stairs ? 1 : 0;
		}
		TestEqual(Name + TEXT("one entrance"), Entrances, 1);
		TestEqual(Name + TEXT("one boss"), Bosses, 1);
		TestEqual(Name + TEXT("side rooms"), Treasures, Rules.SideRooms);
		TestEqual(Name + TEXT("flights of stairs"), Flights, Rules.StairFlights);

		const TArray<FDADungeonPlacement> Placements = FDADungeonKit::Assemble(Layout);
		TestEqual(Name + TEXT("a way through for every door"), CountOf(Placements, EDADungeonPiece::DoorWall) + CountOf(Placements, EDADungeonPiece::ArchWall), Layout.Doors.Num());
	}
	TestFalse(TEXT("Seeds differ"), FDADungeonPlanner::Plan(1, FDADungeonRules()) == FDADungeonPlanner::Plan(2, FDADungeonRules()));
	return true;
}

#endif
