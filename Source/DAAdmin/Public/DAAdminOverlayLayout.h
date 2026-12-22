// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/** A label's box on screen, in pixels (Top < Bottom). */
struct FDAAdminLabelRect
{
	float Left = 0.f;
	float Top = 0.f;
	float Right = 0.f;
	float Bottom = 0.f;

	bool Overlaps(const FDAAdminLabelRect& Other, float Gap) const
	{
		return Left < Other.Right + Gap && Other.Left < Right + Gap && Top < Other.Bottom + Gap && Other.Top < Bottom + Gap;
	}
};

/**
 * Keeps overlay labels from piling on top of each other in a crowd. Labels are placed nearest first; a later label
 * that would cover one already placed is lifted above it, and dropped if it would have to rise too far.
 */
namespace DAAdminOverlayLayout
{
	/**
	 * Lifts InOut until it clears every box in Placed by Gap pixels. True if it fits within MaxLift pixels of where it
	 * started (InOut is then where to draw it); false otherwise (InOut unchanged: skip the label).
	 */
	DAADMIN_API bool Place(const TArray<FDAAdminLabelRect>& Placed, FDAAdminLabelRect& InOut, float Gap, float MaxLift);
}
