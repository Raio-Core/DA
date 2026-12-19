// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/** Shapes the building-block helper can place. Each is an engine basic shape (100 cm across at scale 1). */
enum class EDAAdminShape : uint8
{
	Cube,
	Cylinder,
	Sphere,
	Cone,
	Plane,
};

/**
 * One block of a built-in prefab, in centimetres and degrees relative to the prefab's origin (its floor centre,
 * facing +X). Plain numbers so the layouts can be tested without a world.
 */
struct DAADMIN_API FDAAdminPresetPart
{
	EDAAdminShape Shape = EDAAdminShape::Cube;
	double X = 0.0, Y = 0.0, Z = 0.0;
	double Pitch = 0.0, Yaw = 0.0, Roll = 0.0;
	/** Size in centimetres along each axis. */
	double SizeX = 100.0, SizeY = 100.0, SizeZ = 100.0;
};

/** Grid snapping for the building helpers. Plain math so it can be tested without a world. */
struct DAADMIN_API FDAAdminBuildMath
{
	/** Value rounded to the nearest multiple of Grid. Grid of 0 or less returns Value unchanged. */
	static double Snap(double Value, double Grid);

	/** Yaw in degrees rounded to the nearest Step, then wrapped to [0, 360). */
	static double SnapYaw(double YawDegrees, double StepDegrees);

	/** Block scale clamped so a typo cannot fill the level: each axis 0.1 to MaxScale. */
	static double ClampScale(double Scale, double MaxScale = 50.0);
};

/**
 * Grey-box prefabs that need no assets: wall, doorway, floor, pillar, stairs, ramp, room, tower. A prefab set asset
 * (UDAAdminPrefabSet) can add more or replace these by name.
 */
namespace DAAdminBuildPresets
{
	DAADMIN_API bool ParseShape(const FString& Text, EDAAdminShape& OutShape);
	DAADMIN_API const TCHAR* ShapeName(EDAAdminShape Shape);

	/** Fills OutParts with the named preset. False (and nothing added) for an unknown name. */
	DAADMIN_API bool Build(const FString& Name, TArray<FDAAdminPresetPart>& OutParts);

	DAADMIN_API TArray<FString> GetPresetNames();
}
