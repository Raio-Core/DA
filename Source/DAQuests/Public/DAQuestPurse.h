// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "UObject/WeakObjectPtr.h"

class UDANpcSimulationSubsystem;

/**
 * Where quest coin comes from: the asking NPC's own purse. A quest is only offered if its giver can afford the reward,
 * the reward is taken from the giver when a player accepts (escrow), and it is given back if the quest is abandoned,
 * fails or expires. Nothing here creates coin.
 *
 * The NPC purse lives in the simulation (FDANpcRecord::Coins). FDAQuestSimPurse implements this over it and is what
 * UDAQuestSubsystem uses in game; FDAQuestNullPurse (every NPC broke, so no quest is offered) is the fallback when
 * there is no simulation.
 */
class DAQUESTS_API IDAQuestNpcPurse
{
public:
	virtual ~IDAQuestNpcPurse() = default;

	/** Coin the NPC holds now. 0 for an unknown or dead NPC. */
	virtual int64 GetCoins(FDANpcId Npc) const = 0;

	/** Moves Amount out of the NPC's purse. All or nothing: false (and no change) if they cannot afford it. */
	virtual bool TryTake(FDANpcId Npc, int64 Amount) = 0;

	/** Moves Amount back into the NPC's purse. False if the NPC is gone, in which case the coin is lost with them. */
	virtual bool Give(FDANpcId Npc, int64 Amount) = 0;
};

/** Every NPC is broke. */
class DAQUESTS_API FDAQuestNullPurse : public IDAQuestNpcPurse
{
public:
	virtual int64 GetCoins(FDANpcId Npc) const override { return 0; }
	virtual bool TryTake(FDANpcId Npc, int64 Amount) override { return Amount <= 0; }
	virtual bool Give(FDANpcId Npc, int64 Amount) override { return false; }
};

/** The real purse: the NPC's own coin in the server simulation. Dead or unknown NPCs hold nothing and take nothing. */
class DAQUESTS_API FDAQuestSimPurse : public IDAQuestNpcPurse
{
public:
	explicit FDAQuestSimPurse(UDANpcSimulationSubsystem* InSim) : Sim(InSim) {}

	virtual int64 GetCoins(FDANpcId Npc) const override;
	virtual bool TryTake(FDANpcId Npc, int64 Amount) override;
	virtual bool Give(FDANpcId Npc, int64 Amount) override;

private:
	TWeakObjectPtr<UDANpcSimulationSubsystem> Sim;
};
