// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DADurability.generated.h"

UENUM(BlueprintType)
enum class EDADurabilityCondition : uint8
{
	/** 75% to 100% durability: full effectiveness. */
	Pristine,
	/** 35% to 74% durability: 90% effectiveness. */
	Worn,
	/** 1% to 34% durability: 70% effectiveness. */
	Damaged,
	/** 0% durability: 25% effectiveness until repaired. */
	Broken
};

/**
 * Pure durability rules for worn gear (testable without a world). What a repair costs is in FDARepairRules.
 */
struct DAGAMEPLAY_API FDADurabilityRules
{
public:
	static EDADurabilityCondition GetCondition(int32 Current, int32 Max);
	static float GetEffectivenessMultiplier(int32 Current, int32 Max);
	static int32 ApplyWear(int32 Current, int32 Max, int32 Amount);
	static int32 ApplyRepair(int32 Current, int32 Max, int32 Amount);

	/** Durability left on an item that has lost Wear. Items store what they lost, so a later change to Max just applies. */
	static int32 Remaining(int32 Wear, int32 Max) { return FMath::Clamp(Max - FMath::Max(0, Wear), 0, FMath::Max(0, Max)); }
};
