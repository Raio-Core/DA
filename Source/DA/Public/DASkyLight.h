// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DASkyLight.generated.h"

struct FDASkyState;
struct FDAWeatherLook;

/** What the hour and the weather make of the sun, the moon and the fog. Moods (ADAMoodDirector) are laid on top of this. */
USTRUCT(BlueprintType)
struct DA_API FDASkyLightRules
{
	GENERATED_BODY()

	/** The sun's strength at midday under a clear sky. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun", meta = (ClampMin = "0.1", UIMax = "20.0"))
	float SunIntensity = 10.f;

	/** The sun is never weaker than this by day, whatever the weather. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun", meta = (ClampMin = "0.0", UIMax = "5.0"))
	float MinSunIntensity = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun")
	FLinearColor DayColor = FLinearColor(1.f, 0.96f, 0.9f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun")
	FLinearColor DawnAndDuskColor = FLinearColor(1.f, 0.68f, 0.42f);

	/** The full moon's strength under a clear sky. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon", meta = (ClampMin = "0.01", UIMax = "5.0"))
	float MoonIntensity = 1.4f;

	/** The moon is never weaker than this, even when new or behind storm clouds. Raise it if dark nights are unplayable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float MinMoonIntensity = 0.35f;

	/** The night light never shines from lower than this. On a night without a moon it stands for starlight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon", meta = (ClampMin = "5.0", ClampMax = "80.0", Units = "deg"))
	float MinNightLightElevation = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon")
	FLinearColor MoonColor = FLinearColor(0.45f, 0.58f, 0.85f);

	/** The light stands in for the moon once daylight (0..1) has fallen this low. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moon", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MoonBelowDaylight = 0.05f;

	/** Added to the light at the height of a lightning flash. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Storms", meta = (ClampMin = "0.0", UIMax = "20.0"))
	float LightningIntensity = 5.f;

	/** Fog density in clear weather. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fog", meta = (ClampMin = "0.0", UIMax = "0.1"))
	float ClearFogDensity = 0.015f;

	/** Added to it in the thickest fog weather can bring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fog", meta = (ClampMin = "0.0", UIMax = "0.2"))
	float WeatherFogDensity = 0.035f;

	/**
	 * On: a mood's light and fog are its look in clear weather under a full moon; clouds and a thin moon dim it, and rain
	 * and fog thicken it. Off: where a mood is at full strength its light and fog are used as they are, whatever the weather.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Moods")
	bool bWeatherShowsThroughMoods = true;
};

/** The part of the sky's look that weather and moods both have a say in. */
struct DA_API FDASkyLook
{
	float LightIntensity = 0.f;
	FLinearColor LightColor = FLinearColor::White;
	float FogDensity = 0.f;
};

/** A look to lay over the weather's, and how strongly: 0 leaves the weather alone, 1 is the mood in full. */
struct DA_API FDASkyMood
{
	FDASkyLook Look;
	float Weight = 0.f;

	/** This mood with another laid over it. Applying the result equals applying the two in turn. */
	FDASkyMood Under(const FDASkyLook& Over, float OverWeight) const;
};

/** The sums behind the sky, over plain data so they can be tested without a world. */
struct DA_API FDASkyLight
{
	static bool IsMoonUp(const FDASkyLightRules& Rules, const FDASkyState& Sky);

	/** Towards the sun by day and the moon by night, with the night light kept above MinNightLightElevation. */
	static FVector TowardsLight(const FDASkyLightRules& Rules, const FDASkyState& Sky);

	/** The look the hour, the moon and the weather give, before any mood. */
	static FDASkyLook FromWeather(const FDASkyLightRules& Rules, const FDASkyState& Sky, const FDAWeatherLook& Weather);

	/** That look with a mood on top: the mood scales the light, tints its colour and adds to the fog. */
	static FDASkyLook ApplyMood(const FDASkyLightRules& Rules, float Daylight, const FDASkyLook& Weather, const FDASkyMood& Mood);
};
