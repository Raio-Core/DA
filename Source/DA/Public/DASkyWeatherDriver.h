// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DASkyLight.h"
#include "GameFramework/Actor.h"
#include "DASkyWeatherDriver.generated.h"

class ADirectionalLight;
class AExponentialHeightFog;

/**
 * Drives the level's DirectionalLight (Sun/Moon) and ExponentialHeightFog from
 * UDAWorldEnvironmentSubsystem (FDASkyState + FDAWeatherReport) on both server and clients.
 * It is the only one to set the light's strength and colour and the fog's density: a mood director in the level hands its
 * mood over with SetMood. Numbers are in Project Settings > DarkAge Sky.
 */
UCLASS(Blueprintable)
class DA_API ADASkyWeatherDriver : public AActor
{
	GENERATED_BODY()

public:
	ADASkyWeatherDriver();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky|Weather")
	FName WeatherRegion = FName(TEXT("SunderedReach"));

	/** Lay this mood over the weather from the next frame on, until another is set. This machine only. */
	void SetMood(const FDASkyMood& InMood) { Mood = InMood; }

private:
	void CacheSceneActors();

	/** Stars, clouds, rain and snow. Players' machines only. */
	UPROPERTY(Transient)
	TObjectPtr<class UDASkyShowComponent> Show;

	FDASkyMood Mood;

	TWeakObjectPtr<ADirectionalLight> SunLight;
	TWeakObjectPtr<AExponentialHeightFog> HeightFog;
};
