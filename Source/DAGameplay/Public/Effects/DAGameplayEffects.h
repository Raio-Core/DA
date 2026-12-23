// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "DAGameplayEffects.generated.h"

/** Instant damage through UDAExecCalc_Damage. Set the base amount with SetByCaller Data.Damage. */
UCLASS()
class DAGAMEPLAY_API UDAGE_Damage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDAGE_Damage();
};

/**
 * Shared ability cost: instant, subtracts the activating ability's StaminaCost from Stamina
 * (via UDAMMC_StaminaCost). Set as CostGameplayEffectClass on UDAGameplayAbility.
 */
UCLASS()
class DAGAMEPLAY_API UDAGE_StaminaCost : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDAGE_StaminaCost();
};

/**
 * A meal's buff: timed, adds MaxHealth, MaxStamina and StaminaRegenRate. Every magnitude and the duration are
 * SetByCaller (Data.Buff.*, Data.Duration); FDAConsumables::ServerApply sets them and grants State.WellFed.
 */
UCLASS()
class DAGAMEPLAY_API UDAGE_FoodBuff : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDAGE_FoodBuff();
};

/** A hot meal's warmth: timed (Data.Duration), changes no attribute. FDAConsumables::ServerApply grants Status.Weather.HotFood with it. */
UCLASS()
class DAGAMEPLAY_API UDAGE_HotMeal : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDAGE_HotMeal();
};

/** Instant effect that sets starting attributes for a player. Blueprint subclasses can retune it. */
UCLASS()
class DAGAMEPLAY_API UDAGE_PlayerDefaultAttributes : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDAGE_PlayerDefaultAttributes();
};
