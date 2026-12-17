// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Battles/DABattleSoldier.h"
#include "Battles/DABattleSubsystem.h"

void ADABattleSoldier::SetBattle(int64 InBattleId, int32 InSide, FDANpcId InNpc)
{
	BattleId = InBattleId;
	Side = InSide;
	Npc = InNpc;
}

bool ADABattleSoldier::CanTargetPlayer(const APawn* Pawn) const
{
	const UDABattleSubsystem* Battles = UDABattleSubsystem::Get(this);
	return Battles && Battles->IsEnemyOfSide(BattleId, Side, Pawn);
}
