// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DAEnemyAttack.h"

FString FDAEnemyAttack::Validate() const
{
	if (WindupSeconds < MinWindupSeconds)
	{
		return FString::Printf(TEXT("Attack '%s': windup %.2fs is shorter than the %.2fs a player needs to read the telegraph and dodge."),
			*Name.ToString(), WindupSeconds, MinWindupSeconds);
	}
	if (MaxTargetDistance < MinTargetDistance)
	{
		return FString::Printf(TEXT("Attack '%s': MaxTargetDistance is below MinTargetDistance."), *Name.ToString());
	}
	if (Weight < 1)
	{
		return FString::Printf(TEXT("Attack '%s': Weight must be at least 1."), *Name.ToString());
	}
	if (Damage < 0.f)
	{
		return FString::Printf(TEXT("Attack '%s': Damage is negative."), *Name.ToString());
	}
	if (MinorDamageShare < 0.f || MinorDamageShare > FDAWeaponStats::MaxMinorDamageShare)
	{
		return FString::Printf(TEXT("Attack '%s': MinorDamageShare must be between 0 and 0.5."), *Name.ToString());
	}
	return FString();
}
