// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Dice/DADndWorldInteractions.h"

/** What one shopkeeper and one customer last settled. */
struct FDAHaggleDeal
{
	/** Off what they ask and on top of what they pay, in percent. 0 after a lost haggle. */
	int32 BuyPercent = 0;
	int32 SellPercent = 0;
	/** The bargain ends, and they will talk price again, at this time. */
	double Until = 0.0;

	bool IsBargain() const { return BuyPercent > 0 || SellPercent > 0; }
};

/**
 * Who has haggled with whom, and until when it counts. Keyed by the player's lasting person number, so leaving and
 * coming back clears nothing. Kept in memory only: a server restart wipes the slate for everyone.
 */
struct DALIVELIHOODS_API FDAHaggleBook
{
	/** The deal still in force at Now, or null when they are free to haggle. */
	const FDAHaggleDeal* Find(const FDAPersonRef& Customer, FDANpcId Npc, double Now) const;

	/** Notes the outcome: a bargain for a while, or no more talk of price for a while (longer after a natural 1). */
	void Record(const FDAPersonRef& Customer, FDANpcId Npc, double Now, const FDADiceRollResult& Roll, const FDAWorldDiceRules& Rules);

	int32 Num() const { return Deals.Num(); }

private:
	TMap<TPair<FDAPersonRef, FDANpcId>, FDAHaggleDeal> Deals;
};
