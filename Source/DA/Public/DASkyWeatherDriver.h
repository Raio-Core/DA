// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DASkyWeatherDriver.generated.h"

class ADirectionalLight;
class AExponentialHeightFog;

/**
 * Drives the level's DirectionalLight (Sun/Moon) and ExponentialHeightFog from
 * UDAWorldEnvironmentSubsystem (FDASkyState + FDAWeatherReport) on both server and clients.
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky|Weather", meta = (ClampMin = "0.1"))
	float MaxSunIntensity = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky|Weather", meta = (ClampMin = "0.0"))
	float BaseFogDensity = 0.015f;

private:
	void CacheSceneActors();

	TWeakObjectPtr<ADirectionalLight> SunLight;
	TWeakObjectPtr<AExponentialHeightFog> HeightFog;
};
