// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

struct FDAQuestRules;

/**
 * The path an escorted NPC follows: the escorting player's own footsteps, a point every EscortTrailSpacingCm. Following
 * the trail instead of heading straight for the player takes the NPC the way the player came, round walls and through
 * doors, without needing a navigation mesh.
 */
struct DAQUESTS_API FDAEscortTrail
{
	/** Most points kept. When full the oldest are dropped and the NPC heads for the next one it still has. */
	static constexpr int32 MaxPoints = 128;

	/** Oldest first. */
	TArray<FVector> Points;

	/** Drops a point at LeaderLocation if it is at least Spacing from the newest one. */
	void Record(const FVector& LeaderLocation, float Spacing);

	/** Forgets every point the follower has reached (within Reach, 2D), oldest first. */
	void Consume(const FVector& FollowerLocation, float Reach);

	void Reset() { Points.Reset(); }
};

/** What one escort step decided. */
enum class EDAEscortStep : uint8
{
	/** Walking after the player (or standing close behind them). */
	Following,
	/** The player is too far ahead: the NPC stands and waits. */
	Waiting,
	/** The NPC is at the destination. */
	Arrived,
	/** The NPC waited too long and stopped following. */
	GaveUp,
};

/** One escort in progress, as the server holds it between steps. Not saved: an escort in progress resets on restart. */
struct DAQUESTS_API FDAEscortState
{
	FDAEscortTrail Trail;

	/** Real seconds the player has been beyond the leash, in a row. */
	float AwaySeconds = 0.f;
};

/** What to do with the NPC's body after a step. */
struct FDAEscortMove
{
	bool bMove = false;
	FVector Target = FVector::ZeroVector;
	float Speed = 0.f;
};

/** Escort rules as pure functions, testable without a world. */
struct DAQUESTS_API FDAEscortLogic
{
	/**
	 * Advances an escort by DeltaSeconds given where the NPC, the player and the destination are. Arrival wins over
	 * everything (an NPC at its door is home even if the player ran off). Then the leash: beyond it the NPC waits, and
	 * after EscortGiveUpSeconds gives up. Otherwise it follows the trail while further than EscortFollowDistanceCm.
	 */
	static EDAEscortStep Step(FDAEscortState& State, const FVector& NpcLocation, const FVector& PlayerLocation, const FVector& Destination,
		float DeltaSeconds, const FDAQuestRules& Rules, FDAEscortMove& OutMove);

	/** True if the NPC counts as arrived at Destination (2D, within EscortArriveRadiusCm). */
	static bool HasArrived(const FVector& NpcLocation, const FVector& Destination, const FDAQuestRules& Rules);

	/**
	 * How much of a walk of RouteCm is behind the NPC, 0..95 in steps of 5: straight-line, so a detour can take it back
	 * down. Coarse on purpose, so the player's quest log is only sent again when there is something to see.
	 */
	static int32 ProgressPercent(double RouteCm, const FVector& NpcLocation, const FVector& Destination);
};
