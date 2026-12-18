// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIMinimapTypes.h"

/** Where the minimap sits: the corner it hangs from, its gap from that corner and its edge length, all in HUD units. */
struct FDAMinimapLayout
{
	EDAMinimapCorner Corner = EDAMinimapCorner::TopRight;
	FVector2D Offset = FVector2D(24.0, 24.0);
	float Size = 240.f;
};

/**
 * Minimap maths as pure functions, so they can be tested without a world or a widget. Same convention as the map
 * screen: world +X is north, +Y is east, yaw 0 faces north and headings run clockwise. Screen +X is right, +Y is down.
 */
namespace DAUIMinimapLogic
{
	/** (0,0) for top-left up to (1,1) for bottom-right. Used for both the anchor and the alignment of the box. */
	DAUI_API FVector2D CornerAnchor(EDAMinimapCorner Corner);

	/** Top-left of the box in HUD units for a HUD of ViewportSize. */
	DAUI_API FVector2D TopLeft(const FDAMinimapLayout& Layout, const FVector2D& ViewportSize);

	/**
	 * Keeps the box usable: Size inside [MinSize, MaxSize] and never larger than the HUD, offsets never negative and
	 * the whole box on screen. A HUD with no size yet (first frame) only clamps the size.
	 */
	DAUI_API FDAMinimapLayout Clamp(const FDAMinimapLayout& Layout, const FVector2D& ViewportSize, float MinSize, float MaxSize);

	/**
	 * After a drag: the box's new top-left, turned into a layout hanging from the corner nearest the box's centre,
	 * then clamped. This is what makes a dragged minimap snap to whichever corner it was dropped nearest.
	 */
	DAUI_API FDAMinimapLayout FromTopLeft(const FVector2D& NewTopLeft, float Size, const FVector2D& ViewportSize, float MinSize, float MaxSize);

	/**
	 * Resizing by the grip on the inner corner (the one diagonally opposite the anchor corner, which stays put).
	 * Dragging the grip away from the anchor grows the box; the drag is averaged over both axes to keep it square.
	 * Not clamped; pass the result through Clamp.
	 */
	DAUI_API float ResizeFromDrag(float StartSize, EDAMinimapCorner Corner, const FVector2D& DragDelta);

	/**
	 * World X/Y (cm) to a point in a square minimap SizePx across that shows RadiusCm around Centre.
	 * TopHeadingDeg is the compass heading drawn at the top: 0 keeps north up, the player's heading turns the map with
	 * them. bOutInside is false when the point is outside the square. The result is not clamped.
	 */
	DAUI_API FVector2D WorldToMinimap(const FVector2D& WorldXY, const FVector2D& CentreXY, float RadiusCm, float SizePx, float TopHeadingDeg, bool& bOutInside);

	/** Angle (clockwise degrees) to draw an arrow that points along Heading on a map whose top is TopHeading. */
	DAUI_API float ArrowAngle(float HeadingDeg, float TopHeadingDeg);

	/** Where the "N" goes on a turning map: a point on the edge, Inset in from it, in the direction of north. */
	DAUI_API FVector2D NorthMarker(float SizePx, float TopHeadingDeg, float Inset);

	/**
	 * Zoom: each step in shows a smaller area (radius times 0.8), each step out a larger one, kept inside
	 * [MinRadius, MaxRadius]. A bad current value starts again from the middle of the range.
	 */
	DAUI_API float ZoomRadius(float CurrentRadius, int32 StepsIn, float MinRadius, float MaxRadius);

	/**
	 * The part of the map picture to show, as texture UVs (0..1, V down), for RadiusCm around Centre on a picture
	 * covering WorldMin (bottom-left) to WorldMax (top-right). ExtentScale widens it, for a turning map whose corners
	 * would otherwise be empty. May go past 0..1 near the edges of the picture.
	 */
	DAUI_API void TextureUVRegion(const FVector2D& CentreXY, float RadiusCm, const FVector2D& WorldMin, const FVector2D& WorldMax, float ExtentScale, FVector2D& OutUVMin, FVector2D& OutUVMax);

	/**
	 * What to draw for a pawn near the player, from what the client can see about it. Dead things and things marked
	 * hidden get nothing. Other players are shown only when the project allows it (off by default: no radar in PvP).
	 */
	struct FMarkerFacts
	{
		bool bPlayerControlled = false;
		bool bEnemy = false;
		bool bAnimal = false;
		bool bAggressiveAnimal = false;
		bool bNpc = false;
		bool bDead = false;
		bool bTaggedHidden = false;
	};
	DAUI_API EDAMinimapMarker ResolveMarker(const FMarkerFacts& Facts, bool bShowOtherPlayers);
}
