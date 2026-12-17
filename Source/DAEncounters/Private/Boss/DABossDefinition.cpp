// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Boss/DABossDefinition.h"

int32 FDABossPhaseRules::PhaseForHealth(TConstArrayView<FDABossPhase> Phases, float HealthFraction)
{
	const float Percent = FMath::Clamp(HealthFraction, 0.f, 1.f) * 100.f;
	int32 Result = 0;
	for (int32 Index = 0; Index < Phases.Num(); ++Index)
	{
		if (Percent <= Phases[Index].StartsAtHealthPercent)
		{
			Result = Index;
		}
	}
	return Result;
}

FString FDABossPhaseRules::Validate(TConstArrayView<FDABossPhase> Phases, int32 NumAttacks)
{
	if (Phases.IsEmpty())
	{
		return TEXT("A boss needs at least one phase.");
	}
	if (!FMath::IsNearlyEqual(Phases[0].StartsAtHealthPercent, 100.f))
	{
		return TEXT("The first boss phase must start at 100 percent health.");
	}
	for (int32 Index = 0; Index < Phases.Num(); ++Index)
	{
		if (Index > 0 && Phases[Index].StartsAtHealthPercent >= Phases[Index - 1].StartsAtHealthPercent)
		{
			return FString::Printf(TEXT("Boss phase %d must start at a lower health percent than phase %d."), Index, Index - 1);
		}
		if (Phases[Index].AttackIndices.IsEmpty())
		{
			return FString::Printf(TEXT("Boss phase %d has no attacks."), Index);
		}
		for (const int32 AttackIndex : Phases[Index].AttackIndices)
		{
			if (AttackIndex < 0 || AttackIndex >= NumAttacks)
			{
				return FString::Printf(TEXT("Boss phase %d uses attack %d, which does not exist."), Index, AttackIndex);
			}
		}
	}
	return FString();
}

UDABossDefinition::UDABossDefinition()
{
	FDABossPhase First;
	First.AttackIndices.Add(0);
	Phases.Add(First);
}

FString UDABossDefinition::Validate() const
{
	const FString Base = Super::Validate();
	if (!Base.IsEmpty())
	{
		return Base;
	}
	return FDABossPhaseRules::Validate(Phases, Attacks.Num());
}
