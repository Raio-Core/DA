// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Who hurt an enemy and by how much, keyed by the player's session ID (APlayerState::GetPlayerId). Decides who shares
 * the coin and who gets kill credit. Pure data; the enemy actor feeds it from the damage hook.
 */
class DAENCOUNTERS_API FDAEnemyContribution
{
public:
	void AddDamage(int32 PlayerId, float Damage);

	float GetTotal() const { return Total; }
	float GetDamage(int32 PlayerId) const;

	/** Players whose share of the total damage is at least MinShare, sorted by ID. Empty if nobody did damage. */
	TArray<int32> GetParticipants(float MinShare) const;

	void Reset();

	/**
	 * Splits Total whole coins evenly between Count players; the remainder goes one coin each to the first players,
	 * so nothing is lost or created. Returns the amount for the player at position Index (0-based).
	 */
	static int64 SplitCoins(int64 Total, int32 Count, int32 Index);

private:
	TMap<int32, float> Damage;
	float Total = 0.f;
};
