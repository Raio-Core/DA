// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DASkyWeatherDriver.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Performance/DAPerformanceSettings.h"
#include "World/DAWorldEnvironment.h"

ADASkyWeatherDriver::ADASkyWeatherDriver()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
}

void ADASkyWeatherDriver::BeginPlay()
{
	Super::BeginPlay();
	CacheSceneActors();
}

void ADASkyWeatherDriver::CacheSceneActors()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!SunLight.IsValid())
	{
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			SunLight = *It;
			if (UDirectionalLightComponent* LightComp = Cast<UDirectionalLightComponent>((*It)->GetLightComponent()))
			{
				if (LightComp->Mobility != EComponentMobility::Movable)
				{
					LightComp->SetMobility(EComponentMobility::Movable);
				}
			}
			break;
		}
	}
	if (!HeightFog.IsValid())
	{
		for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
		{
			HeightFog = *It;
			break;
		}
	}
}

void ADASkyWeatherDriver::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const UDAWorldEnvironmentSubsystem* EnvSub = UDAWorldEnvironmentSubsystem::Get(this);
	ADAWorldEnvironment* Env = EnvSub ? EnvSub->GetEnvironment() : nullptr;
	if (!Env)
	{
		return;
	}

	if (!SunLight.IsValid() || !HeightFog.IsValid())
	{
		CacheSceneActors();
	}

	const FDASkyState Sky = Env->GetSkyState();
	FDAWeatherReport Weather;
	Env->GetWeather(WeatherRegion, Weather);

	if (ADirectionalLight* Light = SunLight.Get())
	{
		if (UDirectionalLightComponent* LightComp = Cast<UDirectionalLightComponent>(Light->GetLightComponent()))
		{
			const bool bNight = Sky.Daylight <= 0.05f;
			const FVector LightDir = bNight ? -Sky.MoonDirection : -Sky.SunDirection;
			if (!LightDir.IsNearlyZero())
			{
				if (LightComp->Mobility != EComponentMobility::Movable)
				{
					LightComp->SetMobility(EComponentMobility::Movable);
				}
				const FRotator TargetRot = LightDir.Rotation();
				// Every turn of the light redraws all of its shadows, so it moves in small steps, not every frame.
				const float Step = FDAPerformanceRules::IsEnabled() ? GetDefault<UDAPerformanceSettings>()->Sun.StepDegrees : 0.f;
				if (FDAPerformanceRules::ShouldTurnSun(Light->GetActorRotation(), TargetRot, Step))
				{
					Light->SetActorRotation(TargetRot);
				}
			}

			const float TargetIntensity = bNight
				? FMath::Max(0.15f, Sky.MoonIllumination * 1.4f * Weather.Look.Sunlight)
				: FMath::Max(0.2f, MaxSunIntensity * Sky.Daylight * Weather.Look.Sunlight);
			LightComp->SetIntensity(TargetIntensity);

			FLinearColor LightColor(1.f, 0.96f, 0.9f);
			if (bNight)
			{
				LightColor = FLinearColor(0.45f, 0.58f, 0.85f);
			}
			else if (Sky.Phase == EDADayPhase::Dawn || Sky.Phase == EDADayPhase::Dusk)
			{
				LightColor = FLinearColor(1.f, 0.68f, 0.42f);
			}
			LightComp->SetLightColor(LightColor);
		}
	}

	if (AExponentialHeightFog* FogActor = HeightFog.Get())
	{
		if (UExponentialHeightFogComponent* FogComp = FogActor->GetComponent())
		{
			FogComp->SetFogDensity(BaseFogDensity + Weather.Look.FogDensity * 0.035f);
		}
	}
}
