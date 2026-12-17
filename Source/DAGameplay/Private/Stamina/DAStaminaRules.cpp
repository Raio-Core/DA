// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Stamina/DAStaminaRules.h"

namespace DAStaminaRules
{
	float ComputeRegen(float Current, float Max, float RatePerSecond, float RegenDelay,
		float SecondsSinceSpend, float DeltaSeconds)
	{
		if (Current >= Max || RatePerSecond <= 0.f || DeltaSeconds <= 0.f)
		{
			return Current;
		}
		const float RegenSeconds = FMath::Clamp(SecondsSinceSpend - FMath::Max(RegenDelay, 0.f), 0.f, DeltaSeconds);
		return FMath::Min(Current + RatePerSecond * RegenSeconds, Max);
	}

	bool CanAfford(float Current, float Cost)
	{
		return Current - FMath::Max(Cost, 0.f) >= 0.f;
	}
}
