// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "World/DAWeather.h"
#include "World/DAWorldTime.h"
#include "DAWorldEnvironmentSettings.generated.h"

/**
 * Project Settings > Game > DarkAge World Environment. Saved to Config/DefaultGame.ini.
 * Tuning only: the rules are C++ (FDAWorldTime, FDAWeatherTimeline, ADAWorldEnvironment). The real-to-world
 * time ratio is not here: it belongs to UDASimulationSettings and the running simulation clock.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge World Environment"))
class DASIMULATION_API UDAWorldEnvironmentSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDAWorldEnvironmentSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Turn the sky clock and weather off without removing anything. */
	UPROPERTY(Config, EditAnywhere, Category = "World Environment")
	bool bEnabled = true;

	/** Calendar, sun and moon. */
	UPROPERTY(Config, EditAnywhere, Category = "Time", meta = (ShowOnlyInnerProperties))
	FDAWorldTimeRules Time;

	/** Weather seed, segment lengths, transitions and season effects. */
	UPROPERTY(Config, EditAnywhere, Category = "Weather", meta = (ShowOnlyInnerProperties))
	FDAWeatherRules Weather;

	/** Used for any region that has no entry below. */
	UPROPERTY(Config, EditAnywhere, Category = "Weather", meta = (ShowOnlyInnerProperties))
	FDAClimate DefaultClimate;

	/** Per-region climates, by region name (the same names markets and NPC homes use). */
	UPROPERTY(Config, EditAnywhere, Category = "Weather")
	TArray<FDARegionClimate> RegionClimates;

	/** Replaces the built-in sky values for a weather state. */
	UPROPERTY(Config, EditAnywhere, Category = "Weather")
	TMap<EDAWeatherState, FDAWeatherLook> LookOverrides;

	/**
	 * 0 (default): the sun and moon follow the world clock, the same one NPC work shifts, the economy, dates and
	 * weather run on, so NPCs work in daylight and go home at dark. To see more dawns per session, raise the world's
	 * TimeRatio (DarkAge Simulation) instead. Above 0: real seconds per sky day on a separate, faster sky clock; NPC
	 * hours then no longer match the sun.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Time", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float SkyDayRealSeconds = 0.f;

	/** Real seconds between the server telling clients the world time. Clients keep their own time between updates. */
	UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (ClampMin = "0.5", UIMin = "0.5", Units = "s"))
	float TimeSyncIntervalSeconds = 2.f;

	/** The climate for Region. */
	const FDAClimate& FindClimate(FName Region) const;
};
