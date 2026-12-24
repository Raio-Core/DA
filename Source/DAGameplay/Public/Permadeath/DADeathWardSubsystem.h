// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Permadeath/DAPermadeathTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DADeathWardSubsystem.generated.h"

class ADAPlayerState;

/**
 * Decides whether a player's death is for good, and lets a worn deathward turn it aside. Server only.
 * A stub: it answers NotNeeded to everything and nothing calls it yet. See Docs/TDD/20-Permadeath-And-Wards.md.
 */
UCLASS()
class DAGAMEPLAY_API UDADeathWardSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null on clients. */
	static UDADeathWardSubsystem* GetServer(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	/**
	 * To be called once for each real death, from ADACharacterBase::Die, before loot drops: a ward that held must not
	 * drop, and one that failed must. Being downed is not a death. Whatever it answers, the death itself goes on; only
	 * after NoWard or Failed is it the character's last.
	 */
	EDAWardOutcome TryConsumeWard(ADAPlayerState& Player, const FDAIncomingDeath& IncomingDeath);
};
