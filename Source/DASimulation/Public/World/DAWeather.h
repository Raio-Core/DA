// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "World/DAWorldTime.h"
#include "DAWeather.generated.h"

/** The weather a region can be in. */
UENUM(BlueprintType)
enum class EDAWeatherState : uint8
{
	Clear,
	Overcast,
	Rain,
	Storm,
	Fog,
	Snow,
};

inline constexpr int32 DANumWeatherStates = 6;

/**
 * What a sky, cloud, fog or particle setup should show for a weather state. Every value runs 0..1 so a
 * material parameter can take it as it is. The sky asset reads these; nothing here names an asset.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDAWeatherLook
{
	GENERATED_BODY()

	/** How much of the sky is covered by cloud. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CloudCover = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Rain = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Snow = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FogDensity = 0.f;

	/** 0 = still air, 1 = gale. Scale it to wind speed in the sky or foliage setup. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Wind = 0.1f;

	/** Chance of lightning being visible. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Lightning = 0.f;

	/** How much of the sun's light gets through. 1 = full sun. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Sunlight = 1.f;

	/** The built-in look for a state at full intensity. Settings can override it. */
	static FDAWeatherLook Default(EDAWeatherState State);

	/** Linear blend of two looks, T clamped to 0..1. */
	static FDAWeatherLook Lerp(const FDAWeatherLook& A, const FDAWeatherLook& B, float T);
};

/** One stretch of steady weather in one region. All times are world seconds since the world began. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDAWeatherSegment
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	EDAWeatherState State = EDAWeatherState::Clear;

	/** How strong the state is, 0..1. A light shower and a downpour are both Rain. */
	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	float Intensity = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	double StartSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	double DurationSeconds = 0.0;

	double EndSeconds() const { return StartSeconds + DurationSeconds; }
};

/** A multiplier per season. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDASeasonScale
{
	GENERATED_BODY()

	FDASeasonScale() = default;
	FDASeasonScale(float InSpring, float InSummer, float InAutumn, float InWinter)
		: Spring(InSpring), Summer(InSummer), Autumn(InAutumn), Winter(InWinter)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season", meta = (ClampMin = "0.0"))
	float Spring = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season", meta = (ClampMin = "0.0"))
	float Summer = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season", meta = (ClampMin = "0.0"))
	float Autumn = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season", meta = (ClampMin = "0.0"))
	float Winter = 1.f;

	float Get(EDASeason Season) const;
};

/** How likely each weather state is in a region, before the season. Relative weights, not percentages. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDAClimate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ClampMin = "0.0"))
	float Clear = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ClampMin = "0.0"))
	float Overcast = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ClampMin = "0.0"))
	float Rain = 2.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ClampMin = "0.0"))
	float Storm = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ClampMin = "0.0"))
	float Fog = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ClampMin = "0.0"))
	float Snow = 1.f;

	float GetWeight(EDAWeatherState State) const;
};

/** A region's own climate. Regions not listed use the default climate. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDARegionClimate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate")
	FName Region;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ShowOnlyInnerProperties))
	FDAClimate Climate;
};

/** Tuning for the weather sequence. Durations are world time. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDAWeatherRules
{
	GENERATED_BODY()

	/** Same seed + same settings = the same weather in every region, every run. Change it for a different world. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	int32 Seed = 1337;

	/** Shortest and longest a stretch of steady weather lasts, in world hours. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.1", Units = "Hours"))
	float MinSegmentHours = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.1", Units = "Hours"))
	float MaxSegmentHours = 12.f;

	/** World hours spent blending into the next state at the end of a segment. Never more than half the segment. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.0", Units = "Hours"))
	float TransitionHours = 1.5f;

	/** Weakest a state can be, 0..1. A segment's strength is picked between this and 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinIntensity = 0.4f;

	/** Weight multiplier for the same state following itself. Below 1 keeps the weather moving. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0.0"))
	float RepeatWeightScale = 0.5f;

	/** Snow is rare outside winter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ShowOnlyInnerProperties))
	FDASeasonScale SnowBySeason = FDASeasonScale(0.15f, 0.f, 0.25f, 1.f);

	/** Rain turns to snow in winter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ShowOnlyInnerProperties))
	FDASeasonScale RainBySeason = FDASeasonScale(1.f, 1.f, 1.2f, 0.4f);

	/** Storms favour summer and autumn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ShowOnlyInnerProperties))
	FDASeasonScale StormBySeason = FDASeasonScale(0.8f, 1.4f, 1.2f, 0.4f);

	/** Fog gathers in autumn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ShowOnlyInnerProperties))
	FDASeasonScale FogBySeason = FDASeasonScale(1.f, 0.5f, 1.8f, 1.f);

	double MinSegmentSeconds() const { return FMath::Max(0.1, static_cast<double>(MinSegmentHours)) * 3600.0; }
	double MaxSegmentSeconds() const { return FMath::Max(MinSegmentSeconds(), static_cast<double>(MaxSegmentHours) * 3600.0); }
	double TransitionSeconds() const { return FMath::Max(0.0, static_cast<double>(TransitionHours)) * 3600.0; }
};

/** What a sky setup reads for one region at one moment. Compute with FDAWeatherTimeline::Evaluate. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDAWeatherReport
{
	GENERATED_BODY()

	/** The state the region is in now. */
	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	EDAWeatherState State = EDAWeatherState::Clear;

	/** The state it is heading for. Equal to State when the weather is steady. */
	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	EDAWeatherState NextState = EDAWeatherState::Clear;

	/** 0 while the weather is steady, rising to 1 at the end of a segment as it blends into NextState. */
	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	float TransitionAlpha = 0.f;

	/** Blended values to feed straight into sky, cloud, fog and particle parameters. */
	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	FDAWeatherLook Look;
};

/**
 * One region's weather over time: a chain of segments, each rolled from the seed, the region's name, the
 * segment number and the season, so the same inputs always give the same weather. The timeline only ever
 * moves forward and keeps the current segment and the next one, so replaying means resetting and advancing
 * to the same time. Plain C++, no world.
 */
class DASIMULATION_API FDAWeatherTimeline
{
public:
	/** Starts the chain: segment 0 begins at world second 0. Call AdvanceTo afterwards to catch up. */
	void Reset(const FDAWeatherRules& Rules, const FDAClimate& Climate, const FDAWorldTimeRules& TimeRules, FName Region);

	/** Rolls forward until WorldSeconds is inside the current segment. Returns how many segments passed. */
	int32 AdvanceTo(const FDAWeatherRules& Rules, const FDAClimate& Climate, const FDAWorldTimeRules& TimeRules, FName Region, double WorldSeconds);

	const FDAWeatherSegment& GetCurrent() const { return Current; }
	const FDAWeatherSegment& GetNext() const { return Next; }

	/** The state and look at WorldSeconds for the given pair of segments (also used by clients that only hold the pair). */
	static FDAWeatherReport Evaluate(const FDAWeatherSegment& Current, const FDAWeatherSegment& Next, double WorldSeconds,
		double TransitionSeconds, const TMap<EDAWeatherState, FDAWeatherLook>* LookOverrides = nullptr);

	/**
	 * Replaces the current segment with a chosen state from StartSeconds for DurationSeconds (no blend in), then
	 * rolls a fresh Next after it. The chain carries on from there. For admin and scripted weather.
	 */
	void ForceCurrent(const FDAWeatherRules& Rules, const FDAClimate& Climate, const FDAWorldTimeRules& TimeRules, FName Region,
		EDAWeatherState State, float Intensity, double StartSeconds, double DurationSeconds);

	/** Index of Current in the chain, for tests. */
	int32 GetSegmentIndex() const { return SegmentIndex; }

private:
	FDAWeatherSegment Roll(const FDAWeatherRules& Rules, const FDAClimate& Climate, const FDAWorldTimeRules& TimeRules,
		FName Region, int32 Index, double StartSeconds, const EDAWeatherState* Previous) const;

	FDAWeatherSegment Current;
	FDAWeatherSegment Next;
	int32 SegmentIndex = 0;
};
