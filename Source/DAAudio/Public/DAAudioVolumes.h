// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAAudioVolumes.generated.h"

/** The volume sliders a player gets. Master is not here: the settings screen scales the whole game for it. */
UENUM(BlueprintType)
enum class EDAAudioCategory : uint8
{
	Music,
	Ambience,
	Effects,
	Voice,
	Interface,
	Count UMETA(Hidden),
};

/**
 * The player's volumes for DAAudio's own sounds, 0..1. The settings screen sets them, sounds already playing follow at
 * once. Not saved here: whoever owns the sliders saves them and calls Set again at start.
 */
struct DAAUDIO_API FDAAudioVolumes
{
	static void Set(EDAAudioCategory Category, float Volume);
	static float Get(EDAAudioCategory Category);
	/** Every category back to full. */
	static void Reset();
};
