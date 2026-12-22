// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DADurability.h"

EDADurabilityCondition FDADurabilityRules::GetCondition(int32 Current, int32 Max)
{
	if (Max <= 0)
	{
		return EDADurabilityCondition::Pristine;
	}
	const int32 Clamped = FMath::Clamp(Current, 0, Max);
	if (Clamped <= 0)
	{
		return EDADurabilityCondition::Broken;
	}
	const float Ratio = static_cast<float>(Clamped) / static_cast<float>(Max);
	if (Ratio >= 0.75f)
	{
		return EDADurabilityCondition::Pristine;
	}
	if (Ratio >= 0.35f)
	{
		return EDADurabilityCondition::Worn;
	}
	return EDADurabilityCondition::Damaged;
}

float FDADurabilityRules::GetEffectivenessMultiplier(int32 Current, int32 Max)
{
	switch (GetCondition(Current, Max))
	{
	case EDADurabilityCondition::Pristine: return 1.00f;
	case EDADurabilityCondition::Worn:     return 0.90f;
	case EDADurabilityCondition::Damaged:  return 0.70f;
	case EDADurabilityCondition::Broken:
	default:                               return 0.25f;
	}
}

int32 FDADurabilityRules::ApplyWear(int32 Current, int32 Max, int32 Amount)
{
	if (Max <= 0 || Amount <= 0)
	{
		return FMath::Clamp(Current, 0, FMath::Max(0, Max));
	}
	return FMath::Clamp(Current - Amount, 0, Max);
}

int32 FDADurabilityRules::ApplyRepair(int32 Current, int32 Max, int32 Amount)
{
	if (Max <= 0 || Amount <= 0)
	{
		return FMath::Clamp(Current, 0, FMath::Max(0, Max));
	}
	return FMath::Clamp(Current + Amount, 0, Max);
}

int32 FDADurabilityRules::ComputeRepairCost(int32 Current, int32 Max, int32 CostPerPoint)
{
	if (Max <= 0 || CostPerPoint <= 0)
	{
		return 0;
	}
	const int32 Missing = FMath::Max(0, Max - FMath::Clamp(Current, 0, Max));
	return Missing * CostPerPoint;
}
