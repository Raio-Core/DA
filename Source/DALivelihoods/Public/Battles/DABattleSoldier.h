// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Enemies/DAEnemyCharacter.h"
#include "DABattleSoldier.generated.h"

/**
 * A simulated soldier given a body for a battle. Fights only players who joined the other side; a player who
 * stays out of it, or fights for this soldier's side, is left alone. Its death is the NPC's death.
 */
UCLASS()
class DALIVELIHOODS_API ADABattleSoldier : public ADAEnemyCharacter
{
	GENERATED_BODY()

public:
	/** Server, before FinishSpawning. */
	void SetBattle(int64 InBattleId, int32 InSide, FDANpcId InNpc);

	int64 GetBattleId() const { return BattleId; }
	int32 GetSide() const { return Side; }
	FDANpcId GetNpc() const { return Npc; }

protected:
	virtual bool CanTargetPlayer(const APawn* Pawn) const override;

private:
	int64 BattleId = 0;
	int32 Side = -1;
	FDANpcId Npc;
};
