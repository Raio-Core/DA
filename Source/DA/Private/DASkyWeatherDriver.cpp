// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DASkyWeatherDriver.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "DASkySettings.h"
#include "DASkyShowComponent.h"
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

	const FDASkyLightRules& Rules = GetDefault<UDASkySettings>()->Light;
	FDASkyLook Look = FDASkyLight::ApplyMood(Rules, Sky.Daylight, FDASkyLight::FromWeather(Rules, Sky, Weather.Look), Mood);

	if (!Show)
	{
		Show = NewObject<UDASkyShowComponent>(this, NAME_None, RF_Transient);
		Show->RegisterComponent();
	}
	Show->Show(*Env, Sky, Weather.Look);
	if (const float Flash = Show->GetLightning(); Flash > 0.f)
	{
		Look.LightColor = FMath::Lerp(Look.LightColor, FLinearColor(0.72f, 0.8f, 1.f), Flash);
		Look.LightIntensity += Flash * Rules.LightningIntensity;
	}

	if (ADirectionalLight* Light = SunLight.Get())
	{
		if (UDirectionalLightComponent* LightComp = Cast<UDirectionalLightComponent>(Light->GetLightComponent()))
		{
			const FVector LightDir = -FDASkyLight::TowardsLight(Rules, Sky);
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

			LightComp->SetIntensity(Look.LightIntensity);
			LightComp->SetLightColor(Look.LightColor);
		}
	}

	if (AExponentialHeightFog* FogActor = HeightFog.Get())
	{
		if (UExponentialHeightFogComponent* FogComp = FogActor->GetComponent())
		{
			FogComp->SetFogDensity(Look.FogDensity);
		}
	}
}
