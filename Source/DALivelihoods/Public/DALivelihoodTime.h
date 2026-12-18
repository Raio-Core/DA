// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/** The world clock every livelihood rule runs on. */
namespace DALivelihoodTime
{
	/**
	 * World hours now: the NPC simulation's clock when it is running, otherwise real world time scaled by the
	 * settings' FallbackTimeRatio. Durations in livelihood rules are world hours and are compared to this, never baked.
	 */
	DALIVELIHOODS_API double GetWorldHours(const UObject* WorldContextObject);
}
