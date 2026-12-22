// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAdminOverlayLayout.h"

bool DAAdminOverlayLayout::Place(const TArray<FDAAdminLabelRect>& Placed, FDAAdminLabelRect& InOut, float Gap, float MaxLift)
{
	FDAAdminLabelRect Box = InOut;
	const float StartTop = Box.Top;
	// Each pass lifts the box above one blocker, so it settles in at most one pass per placed label.
	for (int32 Pass = 0; Pass <= Placed.Num(); ++Pass)
	{
		const FDAAdminLabelRect* Blocker = Placed.FindByPredicate([&Box, Gap](const FDAAdminLabelRect& Other) { return Box.Overlaps(Other, Gap); });
		if (!Blocker)
		{
			InOut = Box;
			return true;
		}
		const float Lift = Box.Bottom - (Blocker->Top - Gap);
		Box.Top -= Lift;
		Box.Bottom -= Lift;
		if (StartTop - Box.Top > MaxLift)
		{
			return false;
		}
	}
	return false;
}
