// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DAMoodDirector.generated.h"

class ADASkyWeatherDriver;
class ADirectionalLight;
class AExponentialHeightFog;
class ASkyLight;
class UPostProcessComponent;

/** One look for the sky and the screen. Defaults are the night of the Dark Medieval pack's demo scene. */
USTRUCT(BlueprintType)
struct FDAMood
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood", meta = (ClampMin = "0"))
	float LightIntensity = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	FLinearColor LightColor = FLinearColor(0.33f, 0.44f, 0.46f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood", meta = (ClampMin = "0"))
	float SkyLightIntensity = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood", meta = (ClampMin = "0"))
	float FogDensity = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood", meta = (ClampMin = "0.001"))
	float FogHeightFalloff = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	FLinearColor FogColor = FLinearColor(0.12f, 0.15f, 0.22f);

	/** Metres of clear air in front of the camera before fog starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood", meta = (ClampMin = "0"))
	float FogStartMetres = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float ExposureBias = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float Contrast = 1.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float Saturation = 0.92f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	float WhiteTemperature = 6886.f;

	/** Every value of A moved towards B by T (0..1). */
	static FDAMood Blend(const FDAMood& A, const FDAMood& B, float T);
};

/** A blighted area: inside Radius the Rootrot mood applies, fading out over FadeMetres. */
USTRUCT(BlueprintType)
struct FDAMoodArea
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	FVector Center = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood", meta = (ClampMin = "0"))
	float Radius = 30000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood", meta = (ClampMin = "1"))
	float FadeMetres = 80.f;
};

/**
 * Turns the level's sun, fog, sky light and grade with the server's world clock: day keeps the level's own look, night
 * blends to Night, and Rootrot areas blend to Rootrot around the viewer. Cosmetic only: each client works it out from the
 * replicated clock, nothing is sent. Where the level has a weather driver, that one sets the sun and the fog's density and
 * this hands it the mood to lay on top, so weather still shows at night and in Rootrot.
 * da.Mood.Force 0..1 holds the night blend for tuning (-1 = follow the clock).
 */
UCLASS()
class ADAMoodDirector : public AActor
{
	GENERATED_BODY()

public:
	ADAMoodDirector();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	FDAMood Night;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	FDAMood Rootrot;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	TArray<FDAMoodArea> RootrotAreas;

	/** Lights on actors with this tag are lit at night and in Rootrot areas. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	FName LanternTag = TEXT("DA.Lantern");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood", meta = (ClampMin = "0"))
	float LanternIntensity = 2500.f;

	/** Where the moon stands: degrees above the horizon and compass direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mood")
	FRotator MoonRotation = FRotator(-24.f, 113.f, 0.f);

private:
	/** Sun, sky light and fog. Leaves the sun's strength and colour and the fog's density alone where Driver sets them. */
	void ApplyScene(const FDAMood& Mood, const FVector& SunDirection, const ADASkyWeatherDriver* Driver);
	void ApplyGrade(const FDAMood& Mood, float Weight);
	ADASkyWeatherDriver* FindWeatherDriver();

	UPROPERTY(VisibleAnywhere, Category = "Mood")
	TObjectPtr<UPostProcessComponent> Grade;

	TWeakObjectPtr<ADASkyWeatherDriver> WeatherDriver;
	TWeakObjectPtr<ADirectionalLight> Sun;
	TWeakObjectPtr<AExponentialHeightFog> Fog;
	TWeakObjectPtr<ASkyLight> Sky;
	TArray<TWeakObjectPtr<class ULightComponent>> Lanterns;

	// The level's own daytime values, read once at begin play.
	FDAMood Day;
	FRotator DayRotation = FRotator::ZeroRotator;
};
