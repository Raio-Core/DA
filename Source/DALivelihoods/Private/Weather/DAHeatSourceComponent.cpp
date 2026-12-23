// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Weather/DAHeatSourceComponent.h"
#include "Weather/DAWeatherEffectsSubsystem.h"

void UDAHeatSourceComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UDAWeatherEffectsSubsystem* WeatherEffects = UDAWeatherEffectsSubsystem::Get(this))
	{
		WeatherEffects->RegisterHeatSource(this);
	}
}

void UDAHeatSourceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDAWeatherEffectsSubsystem* WeatherEffects = UDAWeatherEffectsSubsystem::Get(this))
	{
		WeatherEffects->UnregisterHeatSource(this);
	}
	Super::EndPlay(EndPlayReason);
}
