// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "DAWeatherExposureEffect.generated.h"

/**
 * What weather is doing to a player: endless, multiplies StaminaRegenRate, MaxStamina and MoveSpeedScale by the
 * SetByCaller values Data.Weather.*. UDAWeatherEffectsSubsystem puts one on, keeps it up to date and takes it off.
 */
UCLASS()
class DALIVELIHOODS_API UDAGE_WeatherExposure : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UDAGE_WeatherExposure();
};
