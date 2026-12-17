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

/** Instant effect that sets starting attributes for a player. Blueprint subclasses can retune it. */
UCLASS()
class DAGAMEPLAY_API UDAGE_PlayerDefaultAttributes : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDAGE_PlayerDefaultAttributes();
};
