// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Enemies/DAEnemyCharacter.h"
#include "DABossCharacter.generated.h"

class UDABossDefinition;

/**
 * An enemy that fights in phases. Everything else (telegraphs, damage, leash, loot) is the normal enemy: the boss only
 * changes which attacks it may pick, how hard and fast it is, and pauses to roar when a new phase starts.
 * Needs a UDABossDefinition as its definition. A leash reset (everyone dead or gone) puts it back in phase 0 at full health.
 */
UCLASS(Blueprintable)
class DAENCOUNTERS_API ADABossCharacter : public ADAEnemyCharacter
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Boss")
	int32 GetPhase() const { return Phase; }

	const UDABossDefinition* GetBossDefinition() const;

protected:
	/** Cosmetic: a new phase began (roar, lighting, music). Fires on the server and on every client. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Boss")
	void OnPhaseStarted(int32 NewPhase);

	virtual void GetAllowedAttackIndices(TArray<int32>& OutIndices) const override;
	virtual float GetDamageMultiplier() const override;
	virtual float GetCooldownMultiplier() const override;
	virtual float GetSpeedMultiplier() const override;
	virtual bool IsBusy() const override;
	virtual void OnThink() override;

private:
	UFUNCTION()
	void OnRep_Phase(int32 OldPhase);
	void EnterPhaseCosmetics();
	const struct FDABossPhase* GetCurrentPhase() const;

	UPROPERTY(ReplicatedUsing = OnRep_Phase)
	int32 Phase = 0;

	/** Server: the boss does nothing until this time (the roar). */
	double BusyUntil = 0.0;
};
