// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAQuestTypes.h"

class ADAPlayerState;

/** How a quest left a player's log, for an offer source. */
enum class EDAQuestEnd : uint8
{
	/** Turned in and paid. */
	TurnedIn,
	/** The player gave it up. */
	Abandoned,
	/** It ran out of time in the player's log. */
	Expired,
	/** The world stopped needing it (the giver died, or the source said so). */
	NoLongerNeeded,
};

/**
 * Another system that puts quests on the boards: village plight, for one. UDAQuestSubsystem asks every registered source
 * for offers after its own generator, defers to the source on whether those offers are still needed and who may take them,
 * and tells it how each one ended. Rewards, escrow, turn-in and saving stay the quest subsystem's, exactly as for its own
 * quests. Server only.
 */
class DAQUESTS_API IDAQuestOfferSource
{
public:
	virtual ~IDAQuestOfferSource() = default;

	/** True for quests this source made (it is asked about those only). */
	virtual bool OwnsQuest(const FDAQuest& Quest) const = 0;

	/**
	 * Appends up to Room offers for Region's board, QuestId 0 (the board numbers them). Each must have a living Giver whose
	 * home is Region and who is not in BusyGivers, and a reward that giver's purse can reserve.
	 */
	virtual void ProposeOffers(FName Region, const TSet<FDANpcId>& BusyGivers, int32 Room, double NowSimSeconds, TArray<FDAQuest>& OutOffers) = 0;

	/** The board just numbered an offer this source proposed (same order as proposed). */
	virtual void OnOfferPosted(const FDAQuest& Offer) {}

	/** Does the world still need this quest done (on the board or in a log)? The giver being alive is checked as well. */
	virtual bool IsStillNeeded(const FDAQuest& Quest, double NowSimSeconds) const = 0;

	/** May Player take it? Anything but Ok refuses, and the board keeps the offer for someone else. */
	virtual EDAQuestResult CanAccept(const ADAPlayerState& Player, const FDAQuest& Quest) const { return EDAQuestResult::Ok; }

	virtual void OnQuestAccepted(ADAPlayerState& Player, const FDAQuest& Quest) {}

	/** Player is null when the player is not online (a quest kept in a saved log). */
	virtual void OnQuestEnded(ADAPlayerState* Player, const FDAQuest& Quest, EDAQuestEnd How, double NowSimSeconds) {}
};
