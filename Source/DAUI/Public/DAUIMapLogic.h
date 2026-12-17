// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Map and compass maths as pure functions. Convention: world +X is north (up on the map), world +Y is east (right),
 * and a yaw of 0 faces north, so a yaw of 90 faces east, as in Unreal.
 */
namespace DAUIMapLogic
{
	/**
	 * World X/Y (cm) to a point in pixels on a map of MapSize whose bottom-left corner is WorldMin and top-right is
	 * WorldMax. The result is clamped to the map; bOutInside says whether the world point was inside it.
	 * A map with no extent (Max <= Min on an axis) puts that axis in the middle.
	 */
	DAUI_API FVector2D WorldToMap(const FVector2D& WorldXY, const FVector2D& WorldMin, const FVector2D& WorldMax, const FVector2D& MapSize, bool& bOutInside);

	/** Yaw in degrees to a heading 0..360 clockwise from north. */
	DAUI_API float HeadingDegrees(float YawDegrees);

	/** "N", "NE", "E", "SE", "S", "SW", "W" or "NW". */
	DAUI_API const TCHAR* HeadingLabel(float YawDegrees);
}
