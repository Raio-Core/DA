// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Enemies/DAEnemyCharacter.h"
#include "DATownGuard.generated.h"

/**
 * A town's soldier with weapon drawn. Fights only players the town's power wants; everyone else can stand beside one in
 * peace. Its death is the NPC's death. Spawned and sent home by UDATownGuardSubsystem.
 */
UCLASS()
class DALIVELIHOODS_API ADATownGuard : public ADAEnemyCharacter
{
	GENERATED_BODY()

public:
	/** Server, before FinishSpawning. */
	void SetGuard(FDANpcId InNpc, FName InFactionId);

	FDANpcId GetNpc() const { return Npc; }
	FName GetFactionId() const { return FactionId; }

protected:
	virtual bool CanTargetPlayer(const APawn* Pawn) const override;

private:
	FDANpcId Npc;
	FName FactionId;
};
