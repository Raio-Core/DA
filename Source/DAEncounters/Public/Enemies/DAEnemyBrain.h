// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DAEnemyAttack.h"
#include "Enemies/DAEnemyDefinition.h"

/** What an enemy is doing. Server only; clients see the effects (movement, telegraphs), not this. */
enum class EDAEnemyBrainState : uint8
{
	/** At home, nobody noticed. */
	Idle,
	/** Has a target and is walking at it. */
	Chasing,
	/** Committed to an attack until the actor reports it finished. */
	Attacking,
	/** Gave up or was leashed: walking home, ignoring everyone. Hit on the way, it resets (heals) on the spot. */
	Returning,
	Dead,
};

/** What the actor tells the brain each think. The actor does the world queries; the brain only decides. */
struct DAENCOUNTERS_API FDAEnemyBrainInput
{
	double Now = 0.0;
	FVector Self = FVector::ZeroVector;
	FVector Home = FVector::ZeroVector;

	/** The actor's current target: the one it is chasing, or the nearest living player when idle. */
	bool bHasTarget = false;
	FVector Target = FVector::ZeroVector;

	/** When the enemy last took damage from anyone. Being hurt keeps it engaged. */
	double LastHurtTime = -1.0e9;

	/** An attack the actor says could start right now (cooldown ready, target in its range), or INDEX_NONE. */
	int32 StartableAttack = INDEX_NONE;
};

/** What the actor should do about it. Only the first set flag matters in the order listed. */
struct DAENCOUNTERS_API FDAEnemyBrainDecision
{
	EDAEnemyBrainState State = EDAEnemyBrainState::Idle;
	/** Begin the telegraph of attack AttackIndex now. */
	bool bStartAttack = false;
	int32 AttackIndex = INDEX_NONE;
	/** Walk at the target. */
	bool bMoveToTarget = false;
	/** Walk to the home point. */
	bool bMoveHome = false;
	/** The actor should forget its target (and stop any aggro on it). */
	bool bDropTarget = false;
	/** Arrived home after a reset: heal if the definition says so. */
	bool bResetCompleted = false;
};

/**
 * Aggro, chase, leash and give-up rules as a small state machine over plain data. No UObject, no world: the same
 * inputs give the same decisions, so the rules are unit-tested without an actor.
 */
class DAENCOUNTERS_API FDAEnemyBrain
{
public:
	/** How close to home counts as arrived, in cm. */
	static constexpr double HomeArrivedRadius = 150.0;

	/** An idle enemy hurt this recently (s) chases whoever hurt it, however far away they stand. */
	static constexpr double HurtAggroSeconds = 2.0;

	EDAEnemyBrainState GetState() const { return State; }

	FDAEnemyBrainDecision Think(const FDAAggroRules& Rules, const FDAEnemyBrainInput& Input);

	/** The actor finished the attack's recovery. */
	void NotifyAttackFinished();

	/** Permanently stops the brain. */
	void NotifyDied() { State = EDAEnemyBrainState::Dead; }

private:
	static double FlatDistance(const FVector& A, const FVector& B);
	void EnterReturning(double Now);

	EDAEnemyBrainState State = EDAEnemyBrainState::Idle;
	double LastEngagedTime = 0.0;
	/** When it last started walking home (or last reset on the way). Damage after this resets it. */
	double ReturnStartedTime = 0.0;
};

/** Picks which attack to start. Pure, so cooldown, range and weighting are testable. */
struct DAENCOUNTERS_API FDAEnemyAttackSelector
{
	/**
	 * Index into Attacks of an attack that is off cooldown and whose distance band contains TargetDistance, among the
	 * indices in Allowed (all attacks if Allowed is empty). Weighted by FDAEnemyAttack::Weight using Roll, and avoids
	 * repeating LastIndex when another attack qualifies. INDEX_NONE if none qualifies.
	 * ReadyAt[i] is the time attack i is next allowed; it may be shorter than Attacks (missing = ready).
	 */
	static int32 Pick(const TArray<FDAEnemyAttack>& Attacks, TConstArrayView<int32> Allowed, TConstArrayView<double> ReadyAt,
		double Now, double TargetDistance, int32 LastIndex, uint32 Roll);
};
