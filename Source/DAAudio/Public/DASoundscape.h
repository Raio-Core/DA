// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "World/DAWorldTime.h"
#include "DASoundscape.generated.h"

struct FDADungeonLayout;

/** What the player is hearing the world from, boiled down to numbers. Gathered by UDAAudioSubsystem. */
struct DAAUDIO_API FDASoundscapeInput
{
	/** 0 in full night up to 1 in full day (FDASkyState::Daylight). */
	float Daylight = 1.f;
	EDASeason Season = EDASeason::Spring;

	/** The weather on screen, 0..1 each (FDAWeatherLook). */
	float Rain = 0.f;
	float Snow = 0.f;
	float Wind = 0.f;
	float Fog = 0.f;
	float Lightning = 0.f;

	/** 1 inside a settlement, fading to 0 outside it. */
	float Town = 0.f;
	/** Full-loot country. */
	bool bWilds = false;
	/** Inside a dungeon's rooms. */
	bool bDungeon = false;
};

/** When in the day a sound belongs. */
UENUM()
enum class EDASoundTime : uint8
{
	Any,
	Day,
	Night,
	/** Loudest at sunrise and sunset. */
	Twilight,
};

/** Which part of the weather drives a sound: none, or as loud as that weather is strong. */
UENUM()
enum class EDASoundWeather : uint8
{
	Any,
	Rain,
	Snow,
	Wind,
	Fog,
	Lightning,
};

UENUM()
enum class EDASoundPlace : uint8
{
	Any,
	/** In or near a settlement. */
	Town,
	/** Away from settlements. */
	Country,
	/** Away from settlements, in a full-loot zone. */
	Wilds,
};

/**
 * One sound of the surroundings and when it is heard. The conditions multiply, so a sound marked Night and Country
 * is loudest at midnight in the fields and fades out towards dawn and towards the village.
 */
struct DAAUDIO_API FDASoundRule
{
	FName Id;
	EDASoundTime Time = EDASoundTime::Any;
	EDASoundWeather Weather = EDASoundWeather::Any;
	EDASoundPlace Place = EDASoundPlace::Any;
	/** Empty = all year. */
	TArray<EDASeason> Seasons;
	/** How much rain or snow hushes it, 0..1. 1 = silent in a downpour (birds, crickets). */
	float WeatherHush = 0.f;
	/** Loudness when every condition is fully met. */
	float Volume = 1.f;
	/** One is picked at random each time. */
	TArray<FSoftObjectPath> Sounds;

	// ---- One-off sounds only (a thunderclap, a crow) ----

	/** Seconds between tries. */
	float IntervalMin = 10.f;
	float IntervalMax = 30.f;
	/** How far from the listener it plays, in cm. 0 = all around, with no direction. */
	float DistanceMin = 0.f;
	float DistanceMax = 0.f;
};

/** Pure functions from the surroundings to loudness. No world, no audio device: testable. */
struct DAAUDIO_API FDASoundscape
{
	/** How strongly Rule's conditions are met, 0..1, before its Volume. */
	static float Presence(const FDASoundRule& Rule, const FDASoundscapeInput& Input);

	/**
	 * Whether LocalPoint (relative to the dungeon) is in one of its rooms, walls included. Room by room, as one box around
	 * them all would also hold the hillside above the lower ones.
	 */
	static bool IsInDungeon(const FDADungeonLayout& Layout, const FVector& LocalPoint);

	/** 1 inside Radius, easing to 0 over FadeDistance beyond it. */
	static float TownPresence(float DistanceFromCentre, float Radius, float FadeDistance);

	/**
	 * Loudness 0..1 of a voice Age seconds into a sound with Remaining seconds left: eases in over FadeIn and out over
	 * FadeOut. Two voices overlapping by the same fade keep an even loudness, so a loop with a hard end sounds seamless.
	 */
	static float Envelope(float Age, float Remaining, float FadeIn, float FadeOut);

	/** A random entry of Num that is not Previous (unless there is only one). INDEX_NONE when Num is 0. */
	static int32 PickOther(int32 Num, int32 Previous, FRandomStream& Random);
};
