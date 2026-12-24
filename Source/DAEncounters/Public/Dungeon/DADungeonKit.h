// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/DADungeonTypes.h"

/**
 * The dungeon kits: where each mesh's pivot is and which way it faces, and how a layout turns into meshes. Pure data, no world
 * and no assets. Barrow meshes keep the size they were made at.
 *
 * Measured from the pack's files and its example map. In local space, cm:
 *   Wall, CryptWall, DoorWall, ArchWall, VaultLedge: along Y from -400 to 0, seen from +X.
 *   Ceiling, Vault: X 0 to 400, Y -400 to 0. The vault runs along X.
 *   Stairs: X -400 to 0, Y -400 to 0, climbing 200 towards -X.
 *   Everything else has its pivot in the middle of its base, except WallTorch: in the wall, sticking out along +Y.
 *
 * Hideouts and warrens use meshes from several packs, so there the sizes are ours, and FDADungeonMesh::Fit in the settings brings
 * each mesh to them. GetPlaceholder has every size. Pivots that are not in the middle of the base:
 *   TentSheet: middle of the ridge, sloping down along +Y before it is tilted. HangingRoots, Stalactite: where they hang from.
 *   WallRoots: foot of the wall, seen from +X.
 */
struct DAENCOUNTERS_API FDADungeonKit
{
	static constexpr double CellSize = 400.0;
	static constexpr double StoreyHeight = 400.0;
	/** Vaults, ledges and arches start this high. */
	static constexpr double VaultHeight = 200.0;

	static constexpr int32 MaxRooms = 64;
	static constexpr int32 MaxRoomSize = 8;

	/** One cell along a quarter turn. */
	static FIntPoint StepOf(uint8 Turn);

	/** Checks a layout, made by hand or by FDADungeonPlanner. Only Ok layouts may be built. */
	static EDADungeonLayoutResult Validate(const FDADungeonLayout& Layout);

	/** All meshes of a layout, always in the same order for the same layout. Empty if Validate refuses it. */
	static TArray<FDADungeonPlacement> Assemble(const FDADungeonLayout& Layout, const FDADungeonDressing& Dressing = FDADungeonDressing(),
		EDADungeonKitType Kit = EDADungeonKitType::Barrow);

	/** Middle of a room's floor. For Stairs: the top step. */
	static FVector RoomMiddle(const FDADungeonRoom& Room);

	/** Box around every room, in the dungeon's local space. */
	static FBox BoundsOf(const FDADungeonLayout& Layout);

	/**
	 * Every door that leads out of the dungeon. A layout without one gets a single spot against a closed wall of the room with
	 * the Entrance marker, or of the first room. Empty if Validate refuses the layout or no wall is free.
	 */
	static TArray<FDADungeonWayOut> FindWaysOut(const FDADungeonLayout& Layout);

	/** Where the flame of a WallTorch, Brazier or Firepit is, in the piece's local space. False for pieces that give no light. */
	static bool GetFlame(EDADungeonPiece Piece, FVector& OutFlame);

	/** Boxes of the same size and place as the mesh, for machines without the pack. In the piece's local space. */
	static void GetPlaceholder(EDADungeonPiece Piece, TArray<FBox>& OutBoxes);
};
