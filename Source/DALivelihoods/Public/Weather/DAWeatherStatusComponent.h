// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weather/DAWeatherEffects.h"
#include "DAWeatherStatusComponent.generated.h"

/**
 * How cold and wet a player is, for their own screen. UDAWeatherEffectsSubsystem puts one on the player state the first
 * time there is something to show and keeps it up to date; only the owner receives it. Display only: the server never
 * reads it back.
 */
UCLASS(ClassGroup = (DA))
class DALIVELIHOODS_API UDAWeatherStatusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAWeatherStatusComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 0..1, in steps of 0.01. */
	UFUNCTION(BlueprintPure, Category = "DA|Weather")
	float GetChill() const { return ChillPercent / 100.f; }

	/** 0..1, in steps of 0.01. */
	UFUNCTION(BlueprintPure, Category = "DA|Weather")
	float GetWetness() const { return WetnessPercent / 100.f; }

	/** A hearth, forge, campfire or brazier is warming the player. */
	UFUNCTION(BlueprintPure, Category = "DA|Weather")
	bool IsNearFire() const { return bNearFire; }

	/** A hot meal is keeping the player warm. */
	UFUNCTION(BlueprintPure, Category = "DA|Weather")
	bool HasHotFood() const { return bHotFood; }

	/** Server only. */
	void ServerSet(const FDAWeatherExposure& Exposure, bool bInNearFire, bool bInHotFood);

private:
	UPROPERTY(Replicated)
	uint8 ChillPercent = 0;

	UPROPERTY(Replicated)
	uint8 WetnessPercent = 0;

	UPROPERTY(Replicated)
	bool bNearFire = false;

	UPROPERTY(Replicated)
	bool bHotFood = false;
};
