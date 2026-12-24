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
 * Pure durability & repair rules for worn gear (testable without a world).
 */
struct DAGAMEPLAY_API FDADurabilityRules
{
public:
	static EDADurabilityCondition GetCondition(int32 Current, int32 Max);
	static float GetEffectivenessMultiplier(int32 Current, int32 Max);
	static int32 ApplyWear(int32 Current, int32 Max, int32 Amount);
	static int32 ApplyRepair(int32 Current, int32 Max, int32 Amount);
	static int32 ComputeRepairCost(int32 Current, int32 Max, int32 CostPerPoint = 2);
};
