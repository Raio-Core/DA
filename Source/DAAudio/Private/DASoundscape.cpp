// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DASoundscape.h"

namespace DASoundscapePrivate
{
	float Unit(float Value)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.f, 1.f) : 0.f;
	}

	float TimeFactor(EDASoundTime Time, float Daylight)
	{
		switch (Time)
		{
		case EDASoundTime::Day:      return Daylight;
		case EDASoundTime::Night:    return 1.f - Daylight;
		case EDASoundTime::Twilight: return 4.f * Daylight * (1.f - Daylight);
		default:                     return 1.f;
		}
	}

	float WeatherFactor(EDASoundWeather Weather, const FDASoundscapeInput& Input)
	{
		switch (Weather)
		{
		case EDASoundWeather::Rain:      return Unit(Input.Rain);
		case EDASoundWeather::Snow:      return Unit(Input.Snow);
		case EDASoundWeather::Wind:      return Unit(Input.Wind);
		case EDASoundWeather::Fog:       return Unit(Input.Fog);
		case EDASoundWeather::Lightning: return Unit(Input.Lightning);
		default:                         return 1.f;
		}
	}

	float PlaceFactor(EDASoundPlace Place, const FDASoundscapeInput& Input)
	{
		const float Town = Unit(Input.Town);
		switch (Place)
		{
		case EDASoundPlace::Town:    return Town;
		case EDASoundPlace::Country: return 1.f - Town;
		case EDASoundPlace::Wilds:   return Input.bWilds ? 1.f - Town : 0.f;
		default:                     return 1.f;
		}
	}
}

float FDASoundscape::Presence(const FDASoundRule& Rule, const FDASoundscapeInput& Input)
{
	using namespace DASoundscapePrivate;
	if (Rule.Seasons.Num() > 0 && !Rule.Seasons.Contains(Input.Season))
	{
		return 0.f;
	}
	const float Hush = 1.f - Unit(Rule.WeatherHush) * FMath::Max(Unit(Input.Rain), Unit(Input.Snow));
	return Unit(TimeFactor(Rule.Time, Unit(Input.Daylight)) * WeatherFactor(Rule.Weather, Input) * PlaceFactor(Rule.Place, Input) * Hush);
}

float FDASoundscape::TownPresence(float DistanceFromCentre, float Radius, float FadeDistance)
{
	if (FadeDistance <= 0.f)
	{
		return DistanceFromCentre <= Radius ? 1.f : 0.f;
	}
	return 1.f - FMath::SmoothStep(Radius, Radius + FadeDistance, DistanceFromCentre);
}

float FDASoundscape::Envelope(float Age, float Remaining, float FadeIn, float FadeOut)
{
	const float In = FadeIn > 0.f ? FMath::Clamp(Age / FadeIn, 0.f, 1.f) : 1.f;
	const float Out = FadeOut > 0.f ? FMath::Clamp(Remaining / FadeOut, 0.f, 1.f) : 1.f;
	// Equal power: the squares of two crossing voices add up to one.
	return FMath::Sin(In * UE_HALF_PI) * FMath::Sin(Out * UE_HALF_PI);
}

int32 FDASoundscape::PickOther(int32 Num, int32 Previous, FRandomStream& Random)
{
	if (Num <= 0)
	{
		return INDEX_NONE;
	}
	if (Num == 1)
	{
		return 0;
	}
	if (Previous < 0 || Previous >= Num)
	{
		return Random.RandRange(0, Num - 1);
	}
	const int32 Pick = Random.RandRange(0, Num - 2);
	return Pick >= Previous ? Pick + 1 : Pick;
}
