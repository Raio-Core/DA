// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAWorldTime.generated.h"

/** The four seasons. A year starts at the spring equinox. */
UENUM(BlueprintType)
enum class EDASeason : uint8
{
	Spring,
	Summer,
	Autumn,
	Winter,
};

/** Rough light level, for ambience, NPC schedules and lamp lighting. */
UENUM(BlueprintType)
enum class EDADayPhase : uint8
{
	Night,
	/** Sun near the horizon and rising. */
	Dawn,
	Day,
	/** Sun near the horizon and setting. */
	Dusk,
};

/**
 * How world time maps to the sun, the moon and the calendar. Tuning only. Every value is in world time
 * (world seconds, world hours, world days): the 4:1 ratio between real and world time is applied by whoever
 * supplies the world seconds, never here, so changing the ratio at run time cannot break any of this.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDAWorldTimeRules
{
	GENERATED_BODY()

	static constexpr double SecondsPerDay = 86400.0;

	/** World hour (0-24) when the world's clock is at zero. 8 = a new world starts at eight in the morning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Calendar", meta = (ClampMin = "0.0", ClampMax = "24.0", Units = "Hours"))
	float StartHour = 8.f;

	/** Day of the year (0-based) the world's clock starts on. 0 = the spring equinox. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Calendar", meta = (ClampMin = "0"))
	int32 StartDayOfYear = 0;

	/** Days in a year. Four equal seasons, so keep it a multiple of four. At least 4. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Calendar", meta = (ClampMin = "4", UIMin = "4"))
	int32 DaysPerYear = 96;

	/** Days from one new moon to the next. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Calendar", meta = (ClampMin = "2.0", UIMin = "2.0"))
	float LunarCycleDays = 28.f;

	/** Latitude of the world, degrees north. Higher means longer summer days and winter nights. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky", meta = (ClampMin = "-80.0", ClampMax = "80.0"))
	float LatitudeDegrees = 52.f;

	/** How far the sun's path moves between midsummer and midwinter. 0 = no seasons in the sky. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky", meta = (ClampMin = "0.0", ClampMax = "40.0"))
	float AxialTiltDegrees = 23.5f;

	/** Rotates north around the world's up axis. 0 = north is +X and east is +Y. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sky", meta = (ClampMin = "-180.0", ClampMax = "180.0"))
	float NorthYawDegrees = 0.f;

	/** Converts world seconds since the world began into seconds on the calendar (adds the start hour and day). */
	double ToCalendarSeconds(double WorldSeconds) const;
};

/** Everything a sky, light or NPC schedule needs to know about one moment. Compute with FDAWorldTime::Compute. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDASkyState
{
	GENERATED_BODY()

	/** Whole days since the calendar began (day 0 is the first day, whatever StartDayOfYear is). */
	UPROPERTY(BlueprintReadOnly, Category = "Calendar")
	int32 DayNumber = 0;

	/** 0-based day within the year. */
	UPROPERTY(BlueprintReadOnly, Category = "Calendar")
	int32 DayOfYear = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Calendar")
	EDASeason Season = EDASeason::Spring;

	/**
	 * Hour of the day on the sky's clock, 0 up to (not including) 24. This is what the sun and moon show.
	 * When the sky runs faster than the world (see UDAWorldEnvironmentSettings::SkyDayRealSeconds) it is not the
	 * economy's hour: use WorldHour for NPC schedules and anything that must agree with world time.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Calendar")
	float Hour = 0.f;

	/** Hour of the day on the world clock (the one the NPC simulation and economy run on), 0 up to 24. */
	UPROPERTY(BlueprintReadOnly, Category = "Calendar")
	float WorldHour = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Sky")
	EDADayPhase Phase = EDADayPhase::Night;

	/** Unit vector pointing from the world towards the sun. */
	UPROPERTY(BlueprintReadOnly, Category = "Sky")
	FVector SunDirection = FVector::UpVector;

	/** Degrees above the horizon (negative = below). */
	UPROPERTY(BlueprintReadOnly, Category = "Sky")
	float SunElevationDegrees = 0.f;

	/** 0 in full night up to 1 in full day, with a smooth twilight between. For light intensity and ambience. */
	UPROPERTY(BlueprintReadOnly, Category = "Sky")
	float Daylight = 0.f;

	/** Unit vector pointing from the world towards the moon. */
	UPROPERTY(BlueprintReadOnly, Category = "Sky")
	FVector MoonDirection = FVector::UpVector;

	UPROPERTY(BlueprintReadOnly, Category = "Sky")
	float MoonElevationDegrees = 0.f;

	/** 0 = new moon, 0.25 = first quarter, 0.5 = full, 0.75 = last quarter. */
	UPROPERTY(BlueprintReadOnly, Category = "Sky")
	float MoonPhase = 0.f;

	/** Lit fraction of the moon's face, 0 (new) to 1 (full). */
	UPROPERTY(BlueprintReadOnly, Category = "Sky")
	float MoonIllumination = 0.f;
};

/** Pure functions from world time to sky state. No world, no actor: deterministic and unit-testable. */
class DASIMULATION_API FDAWorldTime
{
public:
	/**
	 * Sky and calendar at WorldSeconds since the world began, with the sun and moon following the world's own
	 * day. Bad (non-finite or negative) input counts as 0.
	 */
	static FDASkyState Compute(const FDAWorldTimeRules& Rules, double WorldSeconds);

	/**
	 * The same, but the time of day on the sun and moon comes from SkyDayFraction (0..1 through the sky's day,
	 * wrapped if outside) instead of the world clock. Day number, season, year position and moon phase still
	 * come from WorldSeconds, so dates and seasons agree with the rest of the world however fast the sky turns.
	 */
	static FDASkyState ComputeWithSkyClock(const FDAWorldTimeRules& Rules, double WorldSeconds, double SkyDayFraction);

	/** Season at WorldSeconds. Cheaper than Compute when only the season is needed. */
	static EDASeason SeasonAt(const FDAWorldTimeRules& Rules, double WorldSeconds);
};
