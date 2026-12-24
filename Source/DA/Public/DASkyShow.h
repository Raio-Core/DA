// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DASkyShow.generated.h"

enum class EDASeason : uint8;
struct FDASkyState;
struct FDAWeatherLook;
struct FDAWorldTimeRules;

/** One night of the year when shooting stars fall thick. */
USTRUCT(BlueprintType)
struct DA_API FDAMeteorShower
{
	GENERATED_BODY()

	/** 0-based day of the year it peaks on. Day 0 is the spring equinox. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meteors", meta = (ClampMin = "0"))
	int32 DayOfYear = 0;

	/** How many times more shooting stars than on a common night. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meteors", meta = (ClampMin = "1.0", UIMax = "60.0"))
	float Strength = 25.f;
};

/**
 * What can be seen in the sky and on the ground: stars, shooting stars, lightning, settled snow and season colours.
 * Times are real seconds unless they say otherwise, since they are about what a player watches.
 */
USTRUCT(BlueprintType)
struct DA_API FDASkyShowRules
{
	GENERATED_BODY()

	/** Shooting stars in a real minute of a common clear night, on average. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meteors", meta = (ClampMin = "0.0", UIMax = "10.0"))
	float MeteorsPerMinute = 0.5f;

	/** How long one burns. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meteors", meta = (ClampMin = "0.1", ClampMax = "2.0", Units = "s"))
	float MeteorSeconds = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meteors")
	TArray<FDAMeteorShower> Showers;

	/** Lightning flashes in a real minute when a storm is at its worst. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Storms", meta = (ClampMin = "0.0", UIMax = "30.0"))
	float FlashesPerMinute = 7.f;

	/** World hours of the heaviest snowfall that turn bare ground fully white. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0.1", UIMax = "24.0"))
	float SnowSettleHours = 3.f;

	/** World hours for full snow to melt in spring sun. Winter is much slower, summer faster. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0.1", UIMax = "96.0"))
	float SnowMeltHours = 14.f;

	/** World hours of the heaviest rain that soak dry ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0.05", UIMax = "6.0"))
	float SoakHours = 0.4f;

	/** World hours for soaked ground to dry under a clear sky. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0.1", UIMax = "24.0"))
	float DryHours = 4.f;

	/** Built-in showers: one in late summer, one in midwinter. */
	FDASkyShowRules();
};

/** A shooting star at one moment. Directions point from the world to the sky and turn with nothing. */
struct DA_API FDAMeteor
{
	FVector From = FVector::UpVector;
	FVector To = FVector::UpVector;
	/** 0 at the first glint, 1 when it is gone. */
	float Progress = 0.f;
	/** 0 = there is none. */
	float Brightness = 0.f;
};

/** Snow and water lying on open ground, 0..1. */
struct DA_API FDAGroundCover
{
	float Snow = 0.f;
	float Wet = 0.f;
};

/**
 * The sums behind the sky's show, over plain data. The stars, shooting stars and lightning come from the world clock alone,
 * so every player sees the same ones at the same moment with nothing sent over the network.
 */
struct DA_API FDASkyShow
{
	/** Shooting stars that can burn at once. */
	static constexpr int32 MeteorSlots = 2;

	/** Turns a direction among the stars into a direction in the world: once a day about the pole, and once more a year. */
	static FQuat StarRotation(const FDAWorldTimeRules& Time, const FDASkyState& Sky, double SkyDayFraction);

	/** How many times more shooting stars than usual fall tonight. Showers build and fade over a night either side. */
	static float ShowerStrength(const FDASkyShowRules& Rules, const FDASkyState& Sky, int32 DaysPerYear);

	/** The shooting star burning in Slot, if any. Clock is world seconds divided by the time ratio, so it runs at real speed. */
	static FDAMeteor MeteorAt(const FDASkyShowRules& Rules, double Clock, int32 Slot, float Strength);

	/** How bright lightning is now, 0..1. Storminess is FDAWeatherLook::Lightning. */
	static float LightningAt(const FDASkyShowRules& Rules, double Clock, float Storminess);

	/** The ground after WorldHours more of this weather. */
	static FDAGroundCover Weather(const FDASkyShowRules& Rules, const FDAGroundCover& Ground, const FDAWeatherLook& Look, EDASeason Season, float Daylight, float WorldHours);

	/** A fair guess for a player who has just arrived and did not see what fell before. */
	static FDAGroundCover StartingGround(const FDAWeatherLook& Look, EDASeason Season);

	/** Spring, summer, autumn and winter shares of the land's colour, adding up to 1 and passing smoothly into each other. */
	static FVector4f SeasonShares(int32 DayOfYear, double DayFraction, int32 DaysPerYear);
};
