// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DADungeonTypes.generated.h"

/** What a dungeon is built of. The same layout can be built with any of them. */
UENUM(BlueprintType)
enum class EDADungeonKitType : uint8
{
	/** Dressed stone, burial niches and vaults. */
	Barrow,
	/** Open to the sky: yards behind palisades, with tents, firepits and a lookout tower. */
	BanditHideout,
	/** Rock and earth with the Rootrot growing through it. */
	RootrotWarren,
};

/** One mesh of a dungeon kit. Sizes, pivots and facing are written down in FDADungeonKit. */
UENUM(BlueprintType)
enum class EDADungeonPiece : uint8
{
	Floor,
	Ceiling,
	Wall,
	/** Wall with two burial niches, one above the other, cut 110 cm into the rock behind it. */
	CryptWall,
	/** Wall with a doorway hole. */
	DoorWall,
	/** Stone surround that lines the hole of a DoorWall. */
	DoorSurround,
	/** Upper half of a wall with an arch cut out of it. Nothing below: the way through is as wide as the cell. */
	ArchWall,
	ArchRib,
	/** Barrel vault over one corridor cell. */
	Vault,
	/** Ledge along a wall that closes the gap beside a Vault. */
	VaultLedge,
	/** Climbs half a storey over one cell. */
	Stairs,
	Pillar,
	WallTorch,
	Brazier,
	Coffin,
	SkeletonLying,
	SkeletonSprawled,
	SkeletonSitting,
	Rubble,

	// ---- Bandit Hideout ----

	/** One upright log. Nine side by side close one side of a cell. */
	PalisadeLog,
	/** Beam across the top of a way through a palisade. */
	GateBeam,
	/** One of a tent's two sheets. */
	TentSheet,
	TentPole,
	Firepit,
	Crate,
	Barrel,
	Sack,
	TowerPost,
	TowerDeck,
	TowerRail,
	/** For looks: it cannot be climbed, so nobody sees over the palisade. */
	TowerLadder,

	// ---- Rootrot Warren ----

	/** Rock over a way through. Nothing below it. */
	Lintel,
	Boulder,
	/** Roots that hang from the ceiling. */
	HangingRoots,
	/** Roots spread over a wall. */
	WallRoots,
	/** Roots creeping over the floor. */
	FloorRoots,
	Stalactite,

	Count UMETA(Hidden),
};

UENUM(BlueprintType)
enum class EDADungeonRoomKind : uint8
{
	/** Plain room. In a hideout an open yard, in a warren a cave. */
	Chamber UMETA(DisplayName = "Chamber / Yard / Cave"),
	/** One cell wide, running along its Turn. Vaulted in a barrow. */
	Corridor,
	/** Two cells long. Goes down one storey in the direction of its Turn. Cell is the top end; Size is ignored. */
	Stairs,
	/** Room with burial niches in its walls. In a hideout a yard with tents, in a warren a den thick with roots. */
	Crypt UMETA(DisplayName = "Crypt / Tent Yard / Root Den"),
};

/** A box of cells. A cell is 4 m square and a storey 4 m high. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonRoom
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	EDADungeonRoomKind Kind = EDADungeonRoomKind::Chamber;

	/** Lowest X and Y corner, and the storey (0 at the actor, -1 below it). For Stairs: the top end. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	FIntVector Cell = FIntVector(0, 0, 0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	FIntPoint Size = FIntPoint(3, 3);

	/** Quarter turns: 0 = +X, 1 = +Y, 2 = -X, 3 = -Y. Used by Corridor and Stairs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "3"))
	uint8 Turn = 0;

	bool operator==(const FDADungeonRoom& Other) const
	{
		return Kind == Other.Kind && Cell == Other.Cell && Size == Other.Size && Turn == Other.Turn;
	}
};

/** A way through one side of a cell, into the next room or out of the dungeon. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonDoor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	FIntVector Cell = FIntVector(0, 0, 0);

	/** Which side of the cell: 0 = +X, 1 = +Y, 2 = -X, 3 = -Y. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "3"))
	uint8 Side = 0;

	/** A cell-wide arch instead of a doorway. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bArch = false;

	bool operator==(const FDADungeonDoor& Other) const { return Cell == Other.Cell && Side == Other.Side && bArch == Other.bArch; }
};

/** Where gameplay goes. The kit places no enemies, chests or bosses itself. */
UENUM(BlueprintType)
enum class EDADungeonMarkerKind : uint8
{
	Entrance,
	Enemies,
	Treasure,
	Boss,
};

USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonMarker
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	EDADungeonMarkerKind Kind = EDADungeonMarkerKind::Enemies;

	/** Index into FDADungeonLayout::Rooms. The marker is the middle of that room's floor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0"))
	int32 Room = 0;

	bool operator==(const FDADungeonMarker& Other) const { return Kind == Other.Kind && Room == Other.Room; }
};

/** What a dungeon is furnished with, auto-laid or hand-built. Chances are out of 100. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonDressing
{
	GENERATED_BODY()

	/** A torch on every so many walls of a room or corridor. 1 = every wall, 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "50"))
	int32 WallsPerTorch = 3;

	/** Times the brightness in Project Settings > DarkAge Dungeons. 0 = torches and braziers give no light. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", UIMax = "4"))
	float TorchBrightness = 1.f;

	/** A torch on each half of a flight of stairs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bStairTorches = true;

	/** Braziers in the corners of rooms with a Boss marker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bBossBraziers = true;

	/** Off = corridors have flat ceilings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bVaultedCorridors = true;

	/** Pillars in rooms of 4 by 4 cells and up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bPillars = true;

	/** Off = crypts have plain walls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bBurialNiches = true;

	/** A coffin in the middle of crypts without an Entrance, Treasure or Boss marker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bFloorCoffins = true;

	/** For each burial niche. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 NicheSkeletonChance = 60;

	/** For each burial niche. Niches with neither stay empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 NicheCoffinChance = 20;

	/** For each corner of a room. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 CornerRubbleChance = 33;

	/** For each corner of a room. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 CornerSkeletonChance = 17;

	/** For each corner of a tent yard at least 3 by 3 cells, if no way through is in that corner. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Bandit Hideout", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 TentChance = 75;

	/** A fire in the middle of yards from 3 by 3 cells without an Entrance, Treasure or Boss marker. Tent yards need more than 3 by 3. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Bandit Hideout")
	bool bFirepits = true;

	/** A lookout tower in one corner of yards with a Boss marker, from 3 by 3 cells. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Bandit Hideout")
	bool bLookoutTower = true;

	/** For each corner of a yard without a tent: a crate, barrel or sack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Bandit Hideout", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 CampGoodsChance = 60;

	/** For each cell of a room or tunnel. Twice as likely in root dens. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Rootrot Warren", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 HangingRootChance = 30;

	/** For each wall. Twice as likely in root dens. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Rootrot Warren", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 WallRootChance = 30;

	/** For each cell of a room or tunnel. Twice as likely in root dens. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Rootrot Warren", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 FloorRootChance = 25;

	/** For each cell of a room or tunnel without hanging roots. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Rootrot Warren", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 StalactiteChance = 25;

	/** For each corner of a room. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon|Rootrot Warren", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 BoulderChance = 60;

	/** Torches, a tower, tents and goods. */
	static FDADungeonDressing BanditHideout();

	/** Few and dim torches, roots everywhere, no braziers. */
	static FDADungeonDressing RootrotWarren();
};

/** Everything needed to build the same dungeon on the server and on every client. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonLayout
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	TArray<FDADungeonRoom> Rooms;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	TArray<FDADungeonDoor> Doors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	TArray<FDADungeonMarker> Markers;

	/** Which bones, coffins and rubble FDADungeonDressing's chances come up with. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	int32 DressingSeed = 1;

	bool operator==(const FDADungeonLayout& Other) const
	{
		return DressingSeed == Other.DressingSeed && Rooms == Other.Rooms && Doors == Other.Doors && Markers == Other.Markers;
	}
};

UENUM(BlueprintType)
enum class EDADungeonLayoutResult : uint8
{
	Ok,
	NoRooms,
	TooManyRooms,
	BadRoomSize,
	/** Two rooms share a column. Rooms never sit above each other, even on different storeys. */
	RoomsOverlap,
	/** A door or marker outside every room, two doors in one place, or a door that stairs cannot have. */
	BadDoor,
	BadMarker,
	/** A door between two rooms on different storeys. */
	StoreysDiffer,
	/** Some room cannot be reached from the first one. */
	NotConnected,
};

/** Where a way back to the world can stand, relative to the dungeon. */
struct FDADungeonWayOut
{
	/** On the floor in the line of the wall, with +X into the room. */
	FTransform Transform = FTransform::Identity;
	/** True in a doorway that leads out of the dungeon, false against a closed wall. */
	bool bDoor = false;
};

/** One mesh, relative to the dungeon. */
struct FDADungeonPlacement
{
	EDADungeonPiece Piece = EDADungeonPiece::Floor;
	FTransform Transform = FTransform::Identity;
};
