// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DASkyLight.h"

#include "World/DAWeather.h"
#include "World/DAWorldTime.h"

namespace DASkyLightPrivate
{
	static FDASkyLook Blend(const FDASkyLook& A, const FDASkyLook& B, float T)
	{
		FDASkyLook Out;
		Out.LightIntensity = FMath::Lerp(A.LightIntensity, B.LightIntensity, T);
		Out.LightColor = FMath::Lerp(A.LightColor, B.LightColor, T);
		Out.FogDensity = FMath::Lerp(A.FogDensity, B.FogDensity, T);
		return Out;
	}
}

FDASkyMood FDASkyMood::Under(const FDASkyLook& Over, float OverWeight) const
{
	const float Below = FMath::Clamp(Weight, 0.f, 1.f);
	const float Above = FMath::Clamp(OverWeight, 0.f, 1.f);
	FDASkyMood Out;
	Out.Weight = 1.f - (1.f - Below) * (1.f - Above);
	Out.Look = Out.Weight > 0.f ? DASkyLightPrivate::Blend(Look, Over, Above / Out.Weight) : Look;
	return Out;
}

bool FDASkyLight::IsMoonUp(const FDASkyLightRules& Rules, const FDASkyState& Sky)
{
	return Sky.Daylight <= Rules.MoonBelowDaylight;
}

FVector FDASkyLight::TowardsLight(const FDASkyLightRules& Rules, const FDASkyState& Sky)
{
	if (!IsMoonUp(Rules, Sky))
	{
		return Sky.SunDirection;
	}
	const double Lowest = FMath::DegreesToRadians(static_cast<double>(FMath::Clamp(Rules.MinNightLightElevation, 5.f, 80.f)));
	const FVector Moon = Sky.MoonDirection.GetSafeNormal();
	if (Moon.Z >= FMath::Sin(Lowest))
	{
		return Moon;
	}
	const FVector Level = FVector(Moon.X, Moon.Y, 0.0).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	return Level * FMath::Cos(Lowest) + FVector::UpVector * FMath::Sin(Lowest);
}

FDASkyLook FDASkyLight::FromWeather(const FDASkyLightRules& Rules, const FDASkyState& Sky, const FDAWeatherLook& Weather)
{
	FDASkyLook Out;
	if (IsMoonUp(Rules, Sky))
	{
		Out.LightIntensity = FMath::Max(Rules.MinMoonIntensity, Rules.MoonIntensity * Sky.MoonIllumination * Weather.Sunlight);
		Out.LightColor = Rules.MoonColor;
	}
	else
	{
		Out.LightIntensity = FMath::Max(Rules.MinSunIntensity, Rules.SunIntensity * Sky.Daylight * Weather.Sunlight);
		const bool bLowSun = Sky.Phase == EDADayPhase::Dawn || Sky.Phase == EDADayPhase::Dusk;
		Out.LightColor = bLowSun ? Rules.DawnAndDuskColor : Rules.DayColor;
	}
	Out.FogDensity = Rules.ClearFogDensity + Rules.WeatherFogDensity * Weather.FogDensity;
	return Out;
}

FDASkyLook FDASkyLight::ApplyMood(const FDASkyLightRules& Rules, float Daylight, const FDASkyLook& Weather, const FDASkyMood& Mood)
{
	const float Weight = FMath::Clamp(Mood.Weight, 0.f, 1.f);
	FDASkyLook Out = DASkyLightPrivate::Blend(Weather, Mood.Look, Weight);
	if (Rules.bWeatherShowsThroughMoods)
	{
		// How much brighter or darker the mood is than a clear sky at this hour. Weather has already dimmed its own light, so
		// scaling that by this keeps both. The reference goes smoothly from moon to sun, or the light would jump at dusk.
		const float ClearMoon = FMath::Max(Rules.MoonIntensity, Rules.MinMoonIntensity);
		const float ClearSun = FMath::Max(Rules.SunIntensity, Rules.MinSunIntensity);
		const float ClearSky = FMath::Max(FMath::Lerp(ClearMoon, ClearSun, FMath::Clamp(Daylight, 0.f, 1.f)), UE_KINDA_SMALL_NUMBER);
		Out.LightIntensity = Weather.LightIntensity * FMath::Lerp(1.f, Mood.Look.LightIntensity / ClearSky, Weight);
		// Fog adds up: scaling a thick mood by thick weather would leave nothing to see.
		Out.FogDensity = FMath::Max(0.f, Weather.FogDensity + (Mood.Look.FogDensity - Rules.ClearFogDensity) * Weight);
	}
	return Out;
}
