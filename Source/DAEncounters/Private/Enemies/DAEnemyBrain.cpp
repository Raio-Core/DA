// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAEnemyBrain.h"

double FDAEnemyBrain::FlatDistance(const FVector& A, const FVector& B)
{
	return FVector2D::Distance(FVector2D(A.X, A.Y), FVector2D(B.X, B.Y));
}

FDAEnemyBrainDecision FDAEnemyBrain::Think(const FDAAggroRules& Rules, const FDAEnemyBrainInput& Input)
{
	FDAEnemyBrainDecision Decision;

	switch (State)
	{
	case EDAEnemyBrainState::Dead:
		break;

	case EDAEnemyBrainState::Attacking:
		// Committed: the actor ends the attack, then the next think decides again.
		break;

	case EDAEnemyBrainState::Idle:
	{
		// Shot from beyond its aggro radius (a bow reaches much further), it turns on whoever hurt it instead of
		// standing still until it dies. The actor hands the provoker in as the target.
		const bool bJustHurt = Input.bHasTarget && Input.Now - Input.LastHurtTime <= HurtAggroSeconds;
		if (Input.bHasTarget && (bJustHurt || FlatDistance(Input.Self, Input.Target) <= Rules.AggroRadius))
		{
			State = EDAEnemyBrainState::Chasing;
			LastEngagedTime = Input.Now;
		}
		else if (FlatDistance(Input.Self, Input.Home) > HomeArrivedRadius)
		{
			// Pushed away from home while idle: walk back rather than stand wherever we ended up.
			EnterReturning(Input.Now);
		}
		break;
	}

	case EDAEnemyBrainState::Returning:
		if (FlatDistance(Input.Self, Input.Home) <= HomeArrivedRadius)
		{
			State = EDAEnemyBrainState::Idle;
			Decision.bResetCompleted = true;
		}
		else if (Input.LastHurtTime > ReturnStartedTime)
		{
			// Hit on the walk home: reset now (heal, forget who hurt it) so a leashed enemy can't be shot down for free.
			// It keeps walking home on the next think.
			Decision.bResetCompleted = true;
			ReturnStartedTime = Input.Now;
		}
		break;

	case EDAEnemyBrainState::Chasing:
		break;
	}

	if (State == EDAEnemyBrainState::Chasing)
	{
		const bool bTooFarFromHome = FlatDistance(Input.Self, Input.Home) > Rules.LeashRadius;
		if (Input.bHasTarget && FlatDistance(Input.Self, Input.Target) <= Rules.AggroRadius)
		{
			LastEngagedTime = Input.Now;
		}
		const double LastActive = FMath::Max(LastEngagedTime, Input.LastHurtTime);
		const bool bGaveUp = (Input.Now - LastActive) > Rules.GiveUpSeconds;

		if (!Input.bHasTarget || bTooFarFromHome || bGaveUp)
		{
			EnterReturning(Input.Now);
			Decision.bDropTarget = true;
		}
		else if (Input.StartableAttack != INDEX_NONE)
		{
			State = EDAEnemyBrainState::Attacking;
			Decision.bStartAttack = true;
			Decision.AttackIndex = Input.StartableAttack;
		}
		else
		{
			Decision.bMoveToTarget = true;
		}
	}

	if (State == EDAEnemyBrainState::Returning && !Decision.bResetCompleted)
	{
		Decision.bMoveHome = true;
	}

	Decision.State = State;
	return Decision;
}

void FDAEnemyBrain::EnterReturning(double Now)
{
	State = EDAEnemyBrainState::Returning;
	ReturnStartedTime = Now;
}

void FDAEnemyBrain::NotifyAttackFinished()
{
	if (State == EDAEnemyBrainState::Attacking)
	{
		State = EDAEnemyBrainState::Chasing;
	}
}

int32 FDAEnemyAttackSelector::Pick(const TArray<FDAEnemyAttack>& Attacks, TConstArrayView<int32> Allowed, TConstArrayView<double> ReadyAt,
	double Now, double TargetDistance, int32 LastIndex, uint32 Roll)
{
	TArray<int32, TInlineAllocator<8>> Candidates;
	auto Consider = [&](int32 Index)
	{
		if (!Attacks.IsValidIndex(Index))
		{
			return;
		}
		const FDAEnemyAttack& Attack = Attacks[Index];
		const double Ready = ReadyAt.IsValidIndex(Index) ? ReadyAt[Index] : -1.0e9;
		if (Now >= Ready && TargetDistance >= Attack.MinTargetDistance && TargetDistance <= Attack.MaxTargetDistance)
		{
			Candidates.Add(Index);
		}
	};

	if (Allowed.IsEmpty())
	{
		for (int32 Index = 0; Index < Attacks.Num(); ++Index)
		{
			Consider(Index);
		}
	}
	else
	{
		for (const int32 Index : Allowed)
		{
			Consider(Index);
		}
	}

	if (Candidates.Num() > 1 && LastIndex != INDEX_NONE)
	{
		Candidates.Remove(LastIndex);
	}
	if (Candidates.IsEmpty())
	{
		return INDEX_NONE;
	}

	int64 TotalWeight = 0;
	for (const int32 Index : Candidates)
	{
		TotalWeight += FMath::Max(1, Attacks[Index].Weight);
	}
	int64 Cursor = static_cast<int64>(Roll % static_cast<uint64>(TotalWeight));
	for (const int32 Index : Candidates)
	{
		Cursor -= FMath::Max(1, Attacks[Index].Weight);
		if (Cursor < 0)
		{
			return Index;
		}
	}
	return Candidates.Last();
}
