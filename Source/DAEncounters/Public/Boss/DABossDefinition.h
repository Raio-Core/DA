// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Enemies/DAEnemyDefinition.h"
#include "DABossDefinition.generated.h"

/** One stage of a boss fight. A boss only ever moves forward through its phases. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDABossPhase
{
	GENERATED_BODY()

	/** The phase starts when health falls to this percent. The first phase must be 100 and each next one lower. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase", meta = (ClampMin = "1.0", ClampMax = "100.0"))
	float StartsAtHealthPercent = 100.f;

	/** Indices into the definition's Attacks that the boss may use in this phase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
	TArray<int32> AttackIndices;

	/** Multiplies every attack's damage in this phase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase", meta = (ClampMin = "0.1"))
	float DamageMultiplier = 1.f;

	/** Multiplies chase speed in this phase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase", meta = (ClampMin = "0.1"))
	float SpeedMultiplier = 1.f;

	/**
	 * Multiplies the gap between attacks: below 1 the boss attacks more often. Applied to the cooldown of each attack.
	 * Windups are never shortened: every attack stays dodgeable in every phase.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase", meta = (ClampMin = "0.2"))
	float CooldownMultiplier = 1.f;
};

/** Pure phase rules. */
struct DAENCOUNTERS_API FDABossPhaseRules
{
	/** The phase a boss at HealthFraction (0..1) belongs in. Phases must be in descending StartsAtHealthPercent order. */
	static int32 PhaseForHealth(TConstArrayView<FDABossPhase> Phases, float HealthFraction);

	/** Empty if the phases are well formed for a definition with NumAttacks attacks, otherwise the first problem. */
	static FString Validate(TConstArrayView<FDABossPhase> Phases, int32 NumAttacks);
};

/**
 * A boss: an enemy definition with phases. Its attacks are the normal telegraphed attacks (same fairness rule, windup of
 * at least 0.6s), grouped by phase. Because every attack is telegraphed with a fixed hit time, the player's dodge
 * i-frames beat all of them: dodge so the invulnerable window covers the moment the telegraph ends.
 */
UCLASS(BlueprintType, Const)
class DAENCOUNTERS_API UDABossDefinition : public UDAEnemyDefinition
{
	GENERATED_BODY()

public:
	UDABossDefinition();

	virtual FString Validate() const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss")
	TArray<FDABossPhase> Phases;

	/** On entering a new phase the boss stands still this long (a roar). It is not invulnerable. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss", meta = (ClampMin = "0.0", Units = "s"))
	float PhaseTransitionSeconds = 2.f;

	/** Cosmetic roar for phase changes, from the animation packs. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss|Cosmetic")
	TSoftObjectPtr<UAnimMontage> PhaseTransitionMontage;
};
