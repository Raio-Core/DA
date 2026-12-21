// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAGroupTacticsAndBoss.h"

EDAPackRole FDAGroupTacticsAndBossLogic::AssignPackRole(const int32 MemberIndex, const float HealthFraction,
	const int32 AlliesAlive, const int32 AlliesStarted)
{
	if (ShouldRetreat(HealthFraction, AlliesAlive, AlliesStarted))
	{
		return EDAPackRole::Retreating;
	}

	switch (FMath::Abs(MemberIndex) % 4)
	{
	case 0: return EDAPackRole::Vanguard;
	case 1: return EDAPackRole::FlankLeft;
	case 2: return EDAPackRole::FlankRight;
	default: return EDAPackRole::Skirmisher;
	}
}

FVector FDAGroupTacticsAndBossLogic::ComputeTacticalPosition(const FVector& TargetPos, const FVector& TargetForward,
	const EDAPackRole Role, const float EngageDistanceCm)
{
	const FVector Forward = TargetForward.GetSafeNormal2D().IsNearlyZero()
		? FVector::ForwardVector
		: TargetForward.GetSafeNormal2D();
	const FVector Right(-Forward.Y, Forward.X, 0.f);
	const float Dist = FMath::Max(80.f, EngageDistanceCm);

	switch (Role)
	{
	case EDAPackRole::Vanguard:
		return TargetPos + Forward * Dist;
	case EDAPackRole::FlankLeft:
		return TargetPos - Right * Dist;
	case EDAPackRole::FlankRight:
		return TargetPos + Right * Dist;
	case EDAPackRole::Skirmisher:
		return TargetPos - Forward * (Dist * 1.35f);
	case EDAPackRole::Retreating:
		return TargetPos - Forward * (Dist * 3.0f);
	}
	return TargetPos + Forward * Dist;
}

bool FDAGroupTacticsAndBossLogic::ShouldRetreat(const float HealthFraction, const int32 AlliesAlive,
	const int32 AlliesStarted, const float Cowardice)
{
	if (HealthFraction <= FMath::Clamp(Cowardice, 0.05f, 0.5f))
	{
		return true;
	}
	if (AlliesStarted >= 3 && AlliesAlive <= 1 && HealthFraction < 0.5f)
	{
		return true;
	}
	return false;
}

EDABossPhase FDAGroupTacticsAndBossLogic::EvaluateBossPhase(const float HealthFraction)
{
	if (HealthFraction <= 0.30f)
	{
		return EDABossPhase::Phase3_Desperate;
	}
	if (HealthFraction <= 0.65f)
	{
		return EDABossPhase::Phase2_Enraged;
	}
	return EDABossPhase::Phase1_Guarded;
}

void FDAGroupTacticsAndBossLogic::ComputeDelveBossScaling(const int32 PartySize,
	float& OutHealthMultiplier, float& OutDamageMultiplier)
{
	const int32 ClampedParty = FMath::Clamp(PartySize, 1, 5);
	OutHealthMultiplier = 1.0f + (ClampedParty - 1) * 0.55f;
	OutDamageMultiplier = 1.0f + (ClampedParty - 1) * 0.10f;
}
