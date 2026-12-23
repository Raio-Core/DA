// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/** What the server sees of a helper partway through getting a downed player up. */
struct DAGAMEPLAY_API FDAReviveCheck
{
	bool bVictimStillDowned = true;
	/** Attacking, guarding, dodging, stunned, downed or dead: anything but helping. */
	bool bHelperBusy = false;
	float HelperHealth = 0.f;
	/** Health at the previous check. Any drop means the helper was hit. */
	float HelperHealthBefore = 0.f;
	float Distance = 0.f;
	float MaxDistance = 0.f;
};

/** Rules for helping a downed player up, as pure functions. */
struct DAGAMEPLAY_API FDAReviveRules
{
	/** False if the helper was hit, did something else or walked off, or there is nobody left to help. */
	static bool ShouldContinue(const FDAReviveCheck& Check);

	/** 0..100 for the prompt. 100 only once Elapsed has reached Duration. */
	static int32 ProgressPercent(float Elapsed, float Duration);
};
