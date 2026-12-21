// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAGroupTacticsAndBoss.generated.h"

UENUM(BlueprintType)
enum class EDAPackRole : uint8
{
	Vanguard,
	FlankLeft,
	FlankRight,
	Skirmisher,
	Retreating,
};

UENUM(BlueprintType)
enum class EDABossPhase : uint8
{
	Phase1_Guarded,
	Phase2_Enraged,
	Phase3_Desperate,
};

/** Pure deterministic enemy pack tactics (flanking, morale retreat) and barrow boss phase scaling. */
struct DAENCOUNTERS_API FDAGroupTacticsAndBossLogic
{
	/** Assigns pack roles deterministically by member index so packs fan out instead of stacking. */
	static EDAPackRole AssignPackRole(int32 MemberIndex, float HealthFraction, int32 AlliesAlive, int32 AlliesStarted);

	/** Computes a flank or vanguard world position around TargetPos relative to TargetForward. */
	static FVector ComputeTacticalPosition(const FVector& TargetPos, const FVector& TargetForward,
		EDAPackRole Role, float EngageDistanceCm);

	/** Evaluates whether a pack member should break off and retreat based on health and pack casualties. */
	static bool ShouldRetreat(float HealthFraction, int32 AlliesAlive, int32 AlliesStarted, float Cowardice = 0.25f);

	/** Evaluates boss phase from remaining health fraction (0..1). */
	static EDABossPhase EvaluateBossPhase(float HealthFraction);

	/** Scales boss health and damage for 1..5 delve players without making solo/small groups impossible. */
	static void ComputeDelveBossScaling(int32 PartySize, float& OutHealthMultiplier, float& OutDamageMultiplier);
};
