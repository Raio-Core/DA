// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "DASiegeTarget.generated.h"

struct FDACombatHit;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UDASiegeTarget : public UInterface
{
	GENERATED_BODY()
};

/**
 * Something solid, with no ability system, that weapons can wear down: the walls of a guild's Keep. FDACombatHits::ServerApply
 * is for bodies; swings and shots that meet a wall come here instead.
 */
class DAGAMEPLAY_API IDASiegeTarget
{
	GENERATED_BODY()

public:
	/** Server only. Decides for itself whether Attacker may damage it. True if it took damage. */
	virtual bool ServerTakeSiegeHit(AActor* Attacker, const FDACombatHit& Hit) = 0;
};
