// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Dice/DADndWorldInteractions.h"

/**
 * What one shopkeeper and one customer last settled. A won haggle never changes a price (every customer pays the same):
 * the shopkeeper talks shop instead, and the better it went the more they tell (FDAShopIntel).
 */
struct FDAHaggleDeal
{
	/** 0 after a lost haggle; 1..3 after a won one, by how well it went. */
	int32 IntelDepth = 0;
	/** What they told holds, and they will talk shop again, until this time. */
	double Until = 0.0;

	bool HasIntel() const { return IntelDepth > 0; }
};

/**
 * Who has haggled with whom, and until when it counts. Keyed by the player's lasting person number, so leaving and
 * coming back clears nothing. Kept in memory only: a server restart wipes the slate for everyone.
 */
struct DALIVELIHOODS_API FDAHaggleBook
{
	/** The deal still in force at Now, or null when they are free to haggle. */
	const FDAHaggleDeal* Find(const FDAPersonRef& Customer, FDANpcId Npc, double Now) const;

	/**
	 * Notes the outcome: what they were told, for a while, or no more talk for a while (longer after a natural 1). How much
	 * they are told rises with the margin over the difficulty: depth 1 on a bare win, 2 at a margin of 5, 3 at 10 or on a
	 * natural 20.
	 */
	void Record(const FDAPersonRef& Customer, FDANpcId Npc, double Now, const FDADiceRollResult& Roll, const FDAWorldDiceRules& Rules);

	/** Intel depth for a won roll (0 for a lost one). */
	static int32 DepthFor(const FDADiceRollResult& Roll);

	int32 Num() const { return Deals.Num(); }

private:
	TMap<TPair<FDAPersonRef, FDANpcId>, FDAHaggleDeal> Deals;
};
