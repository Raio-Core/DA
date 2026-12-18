// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMinimapPrefs.h"

FDAMinimapLayout UDAUIMinimapPrefs::GetLayout(float DefaultSize) const
{
	FDAMinimapLayout Layout;
	Layout.Corner = Corner;
	Layout.Offset = Offset;
	Layout.Size = Size > 0.f ? Size : DefaultSize;
	return Layout;
}

void UDAUIMinimapPrefs::SetLayout(const FDAMinimapLayout& Layout)
{
	Corner = Layout.Corner;
	Offset = Layout.Offset;
	Size = Layout.Size;
}

void UDAUIMinimapPrefs::ResetLayout()
{
	// Get() hands out the class default object, which holds the loaded config, so the starting values are written here.
	Corner = EDAMinimapCorner::TopRight;
	Offset = FVector2D(24.0, 24.0);
	Size = 0.f;
	bShown = true;
}

void UDAUIMinimapPrefs::Save()
{
	SaveConfig();
}
