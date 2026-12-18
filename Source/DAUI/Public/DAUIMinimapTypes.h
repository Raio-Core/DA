// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIMinimapTypes.generated.h"

/** Which screen corner the minimap hangs from. Its offset is measured from that corner, so it stays put when the window size changes. */
UENUM(BlueprintType)
enum class EDAMinimapCorner : uint8
{
	TopLeft,
	TopRight,
	BottomLeft,
	BottomRight,
};

/** What the minimap draws under the markers. */
UENUM(BlueprintType)
enum class EDAMinimapBackground : uint8
{
	/** A live top-down camera following the player. Needs no art; costs a small extra render a few times a second. */
	SceneCapture,
	/** The map screen's picture (DarkAge UI > Map > Map Texture), cropped around the player. Free to draw. */
	MapTexture,
	/** A flat parchment colour. Only the markers. */
	Plain,
};

/** What a dot on the minimap stands for. */
enum class EDAMinimapMarker : uint8
{
	None,
	OtherPlayer,
	Hostile,
	Animal,
	Npc,
};
