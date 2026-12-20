// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectExecutionCalculation.h"
#include "DAExecCalc_Damage.generated.h"

/**
 * Damage = SetByCaller(Data.Damage)
 *        x (1 + CritDamage/100) on a crit (CritChance % from the source)
 *        x FDAWeaponRules::ArmourMultiplier(damage type tag on the spec, target's Armour.Class tag)
 *        x the seasonal PvP rule's damage multiplier when both sides are players (UDASeasonSubsystem)
 *        x (1 - DamageReduction/100) on the target, always (previously only applied with a shield up).
 * No damage at all while the target has State.Invulnerable (dodge i-frames), or when source and target are in the same
 * party and the party rules don't allow friendly fire where the target stands (UDAPartySubsystem::IsDamageBlocked).
 * Output goes to the IncomingDamage meta attribute; the attribute set splits it across Shield and Health.
 */
UCLASS()
class DAGAMEPLAY_API UDAExecCalc_Damage : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UDAExecCalc_Damage();

	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};
