// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DAReviveRules.h"

bool FDAReviveRules::ShouldContinue(const FDAReviveCheck& Check)
{
	return Check.bVictimStillDowned
		&& !Check.bHelperBusy
		&& Check.HelperHealth > 0.f
		&& Check.HelperHealth >= Check.HelperHealthBefore - UE_KINDA_SMALL_NUMBER
		&& Check.Distance <= Check.MaxDistance;
}

int32 FDAReviveRules::ProgressPercent(float Elapsed, float Duration)
{
	if (Duration <= 0.f || Elapsed >= Duration)
	{
		return 100;
	}
	return FMath::Clamp(FMath::FloorToInt(100.f * Elapsed / Duration), 0, 99);
}
