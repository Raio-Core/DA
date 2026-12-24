// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DADeathReplay.h"
#include "DAUIUserPrefs.h"

/** What the death replay says and where it draws things, as pure functions so they can be tested without a world. */
namespace DAUIDeathReplayLogic
{
	DAUI_API bool IsWanted(EDADeathReplayChoice Choice, bool bKilledByPlayer);
	DAUI_API FText ChoiceName(EDADeathReplayChoice Choice);

	/** Where playback begins: LeadSeconds before the first blow. */
	DAUI_API float StartSeconds(const FDADeathReplay& Replay, float LeadSeconds);

	/** Where a body was at Seconds, between the two nearest records. False before its first record. */
	DAUI_API bool StepAt(const FDAReplayBody& Body, float Seconds, FVector2D& OutPlace, float& OutYaw, EDAReplayPose& OutPose);

	/** Centimetres from the middle of the plan to its edge: enough for everyone shown after FromSeconds, up to MaxRadius. */
	DAUI_API double ViewRadius(const FDADeathReplay& Replay, float FromSeconds, double MaxRadius);

	/** Plan offset in centimetres (X north, Y east) to a point on a square of Size pixels, north up like the map. Kept inside it. */
	DAUI_API FVector2D ToPlan(const FVector2D& Offset, double Radius, double Size);

	/** "Cleave (heavy) from Barrow Knight". */
	DAUI_API FText Blow(const FDAReplayHit& Hit);
	/** "landed", "blocked", "dodged". */
	DAUI_API FText OutcomeName(const FDAReplayHit& Hit);
	/** "64 x1.5 caught reeling x0.7 your mail = 67". Steps that changed nothing are left out. */
	DAUI_API FText Maths(const FDAReplayHit& Hit);
	/** "health 121 to 54, stamina 38 to 7". Only what changed. */
	DAUI_API FText Cost(const FDAReplayHit& Hit);

	/** What would have helped most, by fixed rules. Empty if none fits: better silent than wrong. */
	DAUI_API FText Lesson(const FDADeathReplay& Replay);
	/** What the deathward did; empty if none was carried. */
	DAUI_API FText DeathwardLine(EDAReplayDeathward Deathward);
}
