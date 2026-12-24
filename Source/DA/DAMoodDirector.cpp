// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAMoodDirector.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "DASkyWeatherDriver.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Performance/DAPerformanceSettings.h"
#include "World/DAWorldEnvironment.h"

static TAutoConsoleVariable<float> CVarDAMoodForce(TEXT("da.Mood.Force"), -1.f,
	TEXT("Hold the night blend at this value (0..1) for tuning. -1 follows the world clock."));

namespace DAMoodPrivate
{
	static FDASkyLook SkyLook(const FDAMood& Mood)
	{
		FDASkyLook Look;
		Look.LightIntensity = Mood.LightIntensity;
		Look.LightColor = Mood.LightColor;
		Look.FogDensity = Mood.FogDensity;
		return Look;
	}
}

FDAMood FDAMood::Blend(const FDAMood& A, const FDAMood& B, float T)
{
	FDAMood Out;
	Out.LightIntensity = FMath::Lerp(A.LightIntensity, B.LightIntensity, T);
	Out.LightColor = FMath::Lerp(A.LightColor, B.LightColor, T);
	Out.SkyLightIntensity = FMath::Lerp(A.SkyLightIntensity, B.SkyLightIntensity, T);
	Out.FogDensity = FMath::Lerp(A.FogDensity, B.FogDensity, T);
	Out.FogHeightFalloff = FMath::Lerp(A.FogHeightFalloff, B.FogHeightFalloff, T);
	Out.FogColor = FMath::Lerp(A.FogColor, B.FogColor, T);
	Out.FogStartMetres = FMath::Lerp(A.FogStartMetres, B.FogStartMetres, T);
	Out.ExposureBias = FMath::Lerp(A.ExposureBias, B.ExposureBias, T);
	Out.Contrast = FMath::Lerp(A.Contrast, B.Contrast, T);
	Out.Saturation = FMath::Lerp(A.Saturation, B.Saturation, T);
	Out.WhiteTemperature = FMath::Lerp(A.WhiteTemperature, B.WhiteTemperature, T);
	return Out;
}

ADAMoodDirector::ADAMoodDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Grade = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Grade"));
	Grade->SetupAttachment(GetRootComponent());
	Grade->bUnbound = true;
	Grade->BlendWeight = 0.f;

	Rootrot.LightIntensity = 2.5f;
	Rootrot.LightColor = FLinearColor(0.45f, 0.40f, 0.25f);
	Rootrot.FogDensity = 0.12f;
	Rootrot.FogColor = FLinearColor(0.09f, 0.08f, 0.04f);
	Rootrot.Saturation = 0.65f;
}

void ADAMoodDirector::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	UWorld* World = GetWorld();
	for (TActorIterator<ADirectionalLight> It(World); It && !Sun.IsValid(); ++It) { Sun = *It; }
	for (TActorIterator<AExponentialHeightFog> It(World); It && !Fog.IsValid(); ++It) { Fog = *It; }
	for (TActorIterator<ASkyLight> It(World); It && !Sky.IsValid(); ++It) { Sky = *It; }
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(LanternTag))
		{
			It->ForEachComponent<ULocalLightComponent>(false, [this](ULocalLightComponent* Light) { Lanterns.Add(Light); });
		}
	}

	if (ADirectionalLight* SunActor = Sun.Get())
	{
		ULightComponent* Light = SunActor->GetLightComponent();
		Light->SetMobility(EComponentMobility::Movable);
		Day.LightIntensity = Light->Intensity;
		Day.LightColor = Light->GetLightColor();
		DayRotation = SunActor->GetActorRotation();
	}
	if (ASkyLight* SkyActor = Sky.Get())
	{
		Day.SkyLightIntensity = SkyActor->GetLightComponent()->Intensity;
		// The sky light has to re-capture as the sky darkens and brightens, or the ground goes black at night.
		SkyActor->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		SkyActor->GetLightComponent()->SetRealTimeCaptureEnabled(true);
	}
	if (AExponentialHeightFog* FogActor = Fog.Get())
	{
		const UExponentialHeightFogComponent* Component = FogActor->GetComponent();
		Day.FogDensity = Component->FogDensity;
		Day.FogHeightFalloff = Component->FogHeightFalloff;
		Day.FogColor = Component->FogInscatteringLuminance;
		Day.FogStartMetres = Component->StartDistance / 100.f;
	}
}

void ADAMoodDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ADASkyWeatherDriver* Driver = WeatherDriver.Get())
	{
		Driver->SetMood(FDASkyMood());
	}
	Super::EndPlay(EndPlayReason);
}

void ADAMoodDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	float NightAlpha = 0.f;
	FVector SunDirection = -DayRotation.Vector();
	const UDAWorldEnvironmentSubsystem* Subsystem = UDAWorldEnvironmentSubsystem::Get(this);
	if (const ADAWorldEnvironment* Environment = Subsystem ? Subsystem->GetEnvironment() : nullptr)
	{
		const FDASkyState State = Environment->GetSkyState();
		NightAlpha = 1.f - State.Daylight;
		SunDirection = State.SunDirection;
	}
	const float Forced = CVarDAMoodForce.GetValueOnGameThread();
	if (Forced >= 0.f)
	{
		NightAlpha = FMath::Min(Forced, 1.f);
	}

	float RotAlpha = 0.f;
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		Player->GetPlayerViewPoint(ViewLocation, ViewRotation);
		for (const FDAMoodArea& Area : RootrotAreas)
		{
			const float Outside = static_cast<float>(FVector::Dist2D(ViewLocation, Area.Center)) - Area.Radius;
			RotAlpha = FMath::Max(RotAlpha, 1.f - FMath::Clamp(Outside / (Area.FadeMetres * 100.f), 0.f, 1.f));
		}
	}

	// Day towards night, then whatever that gives towards Rootrot.
	ADASkyWeatherDriver* Driver = FindWeatherDriver();
	if (Driver)
	{
		FDASkyMood NightMood;
		NightMood.Look = DAMoodPrivate::SkyLook(Night);
		NightMood.Weight = NightAlpha;
		Driver->SetMood(NightMood.Under(DAMoodPrivate::SkyLook(Rootrot), RotAlpha));
	}
	ApplyScene(FDAMood::Blend(FDAMood::Blend(Day, Night, NightAlpha), Rootrot, RotAlpha), SunDirection, Driver);

	// The level has no grade of its own to start from, so the day is no grade at all and only the two moods are mixed.
	const float GradeWeight = 1.f - (1.f - NightAlpha) * (1.f - RotAlpha);
	ApplyGrade(FDAMood::Blend(Night, Rootrot, GradeWeight > 0.f ? RotAlpha / GradeWeight : 0.f), GradeWeight);

	const float Lit = FMath::Max(NightAlpha, RotAlpha);
	for (const TWeakObjectPtr<ULightComponent>& Lantern : Lanterns)
	{
		if (ULightComponent* Light = Lantern.Get())
		{
			Light->SetIntensity(LanternIntensity * Lit);
			Light->SetVisibility(Lit > 0.05f);
		}
	}
}

ADASkyWeatherDriver* ADAMoodDirector::FindWeatherDriver()
{
	// It is spawned by the server and can reach a client after this actor began play.
	if (!WeatherDriver.IsValid())
	{
		for (TActorIterator<ADASkyWeatherDriver> It(GetWorld()); It; ++It)
		{
			WeatherDriver = *It;
			break;
		}
	}
	return WeatherDriver.Get();
}

void ADAMoodDirector::ApplyScene(const FDAMood& Mood, const FVector& SunDirection, const ADASkyWeatherDriver* Driver)
{
	if (ADirectionalLight* SunActor = Sun.Get())
	{
		if (!Driver)
		{
			ULightComponent* Light = SunActor->GetLightComponent();
			Light->SetIntensity(Mood.LightIntensity);
			Light->SetLightColor(Mood.LightColor);
		}
		// The sun follows the clock while it is up; below that the same light stands in as the moon.
		// Every turn redraws all sun shadows. Two actors turning the light to slightly different angles did that many times
		// a second, so where there is a weather driver it alone turns the light, and otherwise it moves in small steps.
		const FDASunPerformance& Rules = GetDefault<UDAPerformanceSettings>()->Sun;
		const bool bTrim = FDAPerformanceRules::IsEnabled();
		if (!bTrim || !Rules.bWeatherDriverOwnsSunDirection || !Driver)
		{
			const FRotator Target = SunDirection.Z > 0.1 ? (-SunDirection).Rotation() : MoonRotation;
			if (!bTrim || FDAPerformanceRules::ShouldTurnSun(SunActor->GetActorRotation(), Target, Rules.StepDegrees))
			{
				SunActor->SetActorRotation(Target);
			}
		}
	}
	if (ASkyLight* SkyActor = Sky.Get())
	{
		SkyActor->GetLightComponent()->SetIntensity(Mood.SkyLightIntensity);
	}
	if (AExponentialHeightFog* FogActor = Fog.Get())
	{
		UExponentialHeightFogComponent* Component = FogActor->GetComponent();
		if (!Driver)
		{
			Component->SetFogDensity(Mood.FogDensity);
		}
		Component->SetFogHeightFalloff(Mood.FogHeightFalloff);
		Component->SetFogInscatteringColor(Mood.FogColor);
		Component->SetStartDistance(Mood.FogStartMetres * 100.f);
	}
}

void ADAMoodDirector::ApplyGrade(const FDAMood& Mood, float Weight)
{
	Grade->BlendWeight = Weight;
	FPostProcessSettings& Settings = Grade->Settings;
	Settings.bOverride_AutoExposureMinBrightness = Settings.bOverride_AutoExposureMaxBrightness = true;
	Settings.AutoExposureMinBrightness = Settings.AutoExposureMaxBrightness = 1.f;
	Settings.bOverride_AutoExposureBias = true;
	Settings.AutoExposureBias = Mood.ExposureBias;
	Settings.bOverride_ColorContrast = true;
	Settings.ColorContrast = FVector4(1.0, 1.0, 1.0, Mood.Contrast);
	Settings.bOverride_ColorSaturation = true;
	Settings.ColorSaturation = FVector4(1.0, 1.0, 1.0, Mood.Saturation);
	Settings.bOverride_WhiteTemp = true;
	Settings.WhiteTemp = Mood.WhiteTemperature;
}
