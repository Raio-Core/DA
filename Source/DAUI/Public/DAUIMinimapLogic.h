// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIMinimapSettings.h"

/**
 * Minimap maths as pure functions, for tests. Same convention as DAUIMapLogic: world +X is north, +Y is east, yaw 0
 * faces north. "Local" points are pixels from the centre of the minimap, x right and y down.
 */
namespace DAUIMinimapLogic
{
	/**
	 * A world X/Y (cm) to a local point. PixelsPerCm is the zoom. MapTurnDegrees turns the map counter-clockwise, so
	 * passing the player's heading puts the way they face at the top; 0 keeps north up.
	 */
	DAUI_API FVector2D WorldToLocal(const FVector2D& WorldXY, const FVector2D& CentreXY, double PixelsPerCm, double MapTurnDegrees);

	/** Inside the minimap? Circle uses the smaller half-size as its radius. */
	DAUI_API bool IsInside(const FVector2D& Local, const FVector2D& HalfSize, EDAMinimapShape Shape);

	/** Moves a point that is outside onto the rim, Inset pixels in, keeping its direction from the centre. Inside points are unchanged. */
	DAUI_API FVector2D PinToEdge(const FVector2D& Local, const FVector2D& HalfSize, EDAMinimapShape Shape, double Inset);

	/** Cuts the segment A-B to the minimap. False if none of it is inside. */
	DAUI_API bool ClipSegment(const FVector2D& A, const FVector2D& B, const FVector2D& HalfSize, EDAMinimapShape Shape, FVector2D& OutA, FVector2D& OutB);

	/**
	 * The next zoom: the level nearest Current, moved by Steps (negative = closer), clamped to the list.
	 * Levels must be sorted smallest first; an empty list returns Current.
	 */
	DAUI_API float StepZoom(float Current, const TArray<float>& Levels, int32 Steps);

	/** (0 or 1, 0 or 1): which edge of the screen the corner is on. */
	DAUI_API FVector2D CornerAnchor(EDAMinimapCorner Corner);

	/** Top-left position for a minimap hung from Corner at Offset, kept fully on a screen of ViewportSize. */
	DAUI_API FVector2D ResolveTopLeft(EDAMinimapCorner Corner, const FVector2D& Offset, const FVector2D& Size, const FVector2D& ViewportSize);

	/** The corner nearest the minimap's centre and the offset from it, for a minimap whose top-left is TopLeft. */
	DAUI_API void SnapToCorner(const FVector2D& TopLeft, const FVector2D& Size, const FVector2D& ViewportSize, EDAMinimapCorner& OutCorner, FVector2D& OutOffset);

	/** Size kept within Min..Max and 90% of the screen; square if bKeepSquare (the larger side wins). */
	DAUI_API FVector2D ClampSize(const FVector2D& Size, const FVector2D& Min, const FVector2D& Max, const FVector2D& ViewportSize, bool bKeepSquare);

	/** "Region_city_01" -> "city 01": strips any of Prefixes from the front (repeatedly), underscores become spaces. */
	DAUI_API FString CleanLabel(const FString& Raw, const TArray<FString>& Prefixes);

	/** Points around a circle of Radius at Centre, closed (first point repeated). */
	DAUI_API TArray<FVector2D> CirclePoints(const FVector2D& Centre, double Radius, int32 Segments);
}
