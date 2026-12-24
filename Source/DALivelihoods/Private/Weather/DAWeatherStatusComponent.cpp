// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Weather/DAWeatherStatusComponent.h"
#include "Net/UnrealNetwork.h"

UDAWeatherStatusComponent::UDAWeatherStatusComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDAWeatherStatusComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDAWeatherStatusComponent, ChillPercent, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAWeatherStatusComponent, WetnessPercent, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAWeatherStatusComponent, bNearFire, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDAWeatherStatusComponent, bHotFood, COND_OwnerOnly);
}

void UDAWeatherStatusComponent::ServerSet(const FDAWeatherExposure& Exposure, bool bInNearFire, bool bInHotFood)
{
	ChillPercent = static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(Exposure.Chill, 0.f, 1.f) * 100.f));
	WetnessPercent = static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(Exposure.Wetness, 0.f, 1.f) * 100.f));
	bNearFire = bInNearFire;
	bHotFood = bInHotFood;
}
