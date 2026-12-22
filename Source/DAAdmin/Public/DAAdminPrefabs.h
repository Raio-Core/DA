// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/** Basic shapes a prefab piece can use. Each is a "da place" alias (an engine basic shape, 100 cm across at scale 1). */
enum class EDAAdminPrefabShape : uint8
{
	Cube,
	Cylinder,
	Sphere,
	Cone,
	Plane,
};

/**
 * One piece of a grey-box prefab, in centimetres and degrees relative to the prefab's origin (its floor centre,
 * facing +X). Plain numbers so the layouts can be tested without a world.
 */
struct DAADMIN_API FDAAdminPrefabPiece
{
	EDAAdminPrefabShape Shape = EDAAdminPrefabShape::Cube;

	/** Centre of the piece. */
	double X = 0.0, Y = 0.0, Z = 0.0;

	double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;

	/** Size along each axis. */
	double SizeX = 100.0, SizeY = 100.0, SizeZ = 100.0;
};

/**
 * Grey-box prefabs that need no assets ("da prefab <name>"): wall, doorway, floor, pillar, stairs, ramp, room, tower.
 * Each piece is placed as an ordinary block-out prop, so "da props save | load | clear | undo" cover prefabs too.
 */
namespace DAAdminPrefabs
{
	/** The "da place" alias for a shape ("cube", "cylinder", ...). */
	DAADMIN_API const TCHAR* ShapeAlias(EDAAdminPrefabShape Shape);

	DAADMIN_API TArray<FString> GetNames();

	/** Fills OutPieces with the named prefab (case-insensitive). False, and nothing added, for an unknown name. */
	DAADMIN_API bool Build(const FString& Name, TArray<FDAAdminPrefabPiece>& OutPieces);

	/** Where the prefab's floor centre goes: Point with X and Y snapped to Grid (Z kept, so it sits on the surface). */
	DAADMIN_API FVector Origin(const FVector& Point, double Grid);

	/** Where a piece's centre lands: its offset times Scale, turned YawDegrees about Z, added to PrefabOrigin. */
	DAADMIN_API FVector PieceLocation(const FDAAdminPrefabPiece& Piece, const FVector& PrefabOrigin, double YawDegrees, double Scale);

	/** A piece's actor scale for a 100 cm basic shape, times Scale. */
	DAADMIN_API FVector PieceScale(const FDAAdminPrefabPiece& Piece, double Scale);
}
