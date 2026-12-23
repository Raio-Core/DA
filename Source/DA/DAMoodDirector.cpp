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
	FDAMood Mixed = Night;
	float Alpha = NightAlpha;
	if (RotAlpha > 0.f)
	{
		const FDAMood& From = NightAlpha > 0.f ? Night : Day;
		Mixed = Rootrot;
		Mixed.LightIntensity = FMath::Lerp(FMath::Lerp(Day.LightIntensity, From.LightIntensity, NightAlpha), Rootrot.LightIntensity, RotAlpha);
		Mixed.LightColor = FMath::Lerp(FMath::Lerp(Day.LightColor, Night.LightColor, NightAlpha), Rootrot.LightColor, RotAlpha);
		Mixed.SkyLightIntensity = FMath::Lerp(FMath::Lerp(Day.SkyLightIntensity, Night.SkyLightIntensity, NightAlpha), Rootrot.SkyLightIntensity, RotAlpha);
		Mixed.FogDensity = FMath::Lerp(FMath::Lerp(Day.FogDensity, Night.FogDensity, NightAlpha), Rootrot.FogDensity, RotAlpha);
		Mixed.FogColor = FMath::Lerp(FMath::Lerp(Day.FogColor, Night.FogColor, NightAlpha), Rootrot.FogColor, RotAlpha);
		Alpha = 1.f;
	}
	Apply(Mixed, Alpha, SunDirection);
	Grade->BlendWeight = FMath::Max(NightAlpha, RotAlpha);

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

bool ADAMoodDirector::HasWeatherDriver()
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
	return WeatherDriver.IsValid();
}

void ADAMoodDirector::Apply(const FDAMood& Mood, float Alpha, const FVector& SunDirection)
{
	if (ADirectionalLight* SunActor = Sun.Get())
	{
		ULightComponent* Light = SunActor->GetLightComponent();
		Light->SetIntensity(FMath::Lerp(Day.LightIntensity, Mood.LightIntensity, Alpha));
		Light->SetLightColor(FMath::Lerp(Day.LightColor, Mood.LightColor, Alpha));
		// The sun follows the clock while it is up; below that the same light stands in as the moon.
		// Every turn redraws all sun shadows. Two actors turning the light to slightly different angles did that many times
		// a second, so where there is a weather driver it alone turns the light, and otherwise it moves in small steps.
		const FDASunPerformance& Rules = GetDefault<UDAPerformanceSettings>()->Sun;
		const bool bTrim = FDAPerformanceRules::IsEnabled();
		if (!bTrim || !Rules.bWeatherDriverOwnsSunDirection || !HasWeatherDriver())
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
		SkyActor->GetLightComponent()->SetIntensity(FMath::Lerp(Day.SkyLightIntensity, Mood.SkyLightIntensity, Alpha));
	}
	if (AExponentialHeightFog* FogActor = Fog.Get())
	{
		UExponentialHeightFogComponent* Component = FogActor->GetComponent();
		Component->SetFogDensity(FMath::Lerp(Day.FogDensity, Mood.FogDensity, Alpha));
		Component->SetFogHeightFalloff(FMath::Lerp(Day.FogHeightFalloff, Mood.FogHeightFalloff, Alpha));
		Component->SetFogInscatteringColor(FMath::Lerp(Day.FogColor, Mood.FogColor, Alpha));
		Component->SetStartDistance(FMath::Lerp(Day.FogStartMetres, Mood.FogStartMetres, Alpha) * 100.f);
	}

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
