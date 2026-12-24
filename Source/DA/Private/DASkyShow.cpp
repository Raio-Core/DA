// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DASkyShow.h"

#include "World/DAWeather.h"
#include "World/DAWorldTime.h"

namespace DASkyShowPrivate
{
	/** The same stream for the same window on every machine. */
	static FRandomStream Stream(int64 Window, uint32 Salt)
	{
		return FRandomStream(static_cast<int32>(HashCombineFast(GetTypeHash(Window), Salt)));
	}

	/** Splits the clock into windows of Length seconds. False if the clock is not usable. */
	static bool Split(double Clock, double Length, int64& OutWindow, double& OutInto)
	{
		if (!FMath::IsFinite(Clock) || Clock < 0.0 || Length <= 0.0)
		{
			return false;
		}
		OutWindow = FMath::FloorToInt64(Clock / Length);
		OutInto = Clock - static_cast<double>(OutWindow) * Length;
		return true;
	}

	static float MeltSpeed(EDASeason Season)
	{
		switch (Season)
		{
		case EDASeason::Summer: return 4.f;
		case EDASeason::Winter: return 0.12f;
		default: return 1.f;
		}
	}
}

FDASkyShowRules::FDASkyShowRules()
{
	FDAMeteorShower Summer;
	Summer.DayOfYear = 38;
	Summer.Strength = 30.f;
	FDAMeteorShower Winter;
	Winter.DayOfYear = 74;
	Winter.Strength = 20.f;
	Showers = {Summer, Winter};
}

FQuat FDASkyShow::StarRotation(const FDAWorldTimeRules& Time, const FDASkyState& Sky, double SkyDayFraction)
{
	const double Latitude = FMath::DegreesToRadians(static_cast<double>(Time.LatitudeDegrees));
	const FVector Pole = FVector(FMath::Cos(Latitude), 0.0, FMath::Sin(Latitude)).RotateAngleAxis(Time.NorthYawDegrees, FVector::UpVector);
	const double Year = static_cast<double>(Sky.DayOfYear) / FMath::Max(4, Time.DaysPerYear);
	return FQuat(Pole, UE_DOUBLE_TWO_PI * FMath::Frac(SkyDayFraction + Year));
}

float FDASkyShow::ShowerStrength(const FDASkyShowRules& Rules, const FDASkyState& Sky, int32 DaysPerYear)
{
	const float Year = static_cast<float>(FMath::Max(4, DaysPerYear));
	// Counted from noon, so that one night is one night and does not change at midnight.
	const float Now = static_cast<float>(Sky.DayOfYear) + (Sky.Hour - 12.f) / 24.f;
	float Best = 1.f;
	for (const FDAMeteorShower& Shower : Rules.Showers)
	{
		float Away = FMath::Fmod(FMath::Abs(Now - (static_cast<float>(Shower.DayOfYear) + 0.5f)), Year);
		Away = FMath::Min(Away, Year - Away);
		Best = FMath::Max(Best, FMath::Lerp(1.f, Shower.Strength, FMath::Clamp(1.5f - Away, 0.f, 1.f)));
	}
	return Best;
}

FDAMeteor FDASkyShow::MeteorAt(const FDASkyShowRules& Rules, double Clock, int32 Slot, float Strength)
{
	FDAMeteor Out;
	const double Burn = FMath::Clamp(static_cast<double>(Rules.MeteorSeconds), 0.1, 2.0);
	const double Length = Burn * 1.5;
	int64 Window = 0;
	double Into = 0.0;
	if (!DASkyShowPrivate::Split(Clock, Length, Window, Into))
	{
		return Out;
	}
	FRandomStream Random = DASkyShowPrivate::Stream(Window, 7919u + static_cast<uint32>(Slot) * 104729u);
	const double Chance = Rules.MeteorsPerMinute * FMath::Max(0.f, Strength) * Length / 60.0 / MeteorSlots;
	if (Random.GetFraction() >= Chance)
	{
		return Out;
	}
	const double Start = Random.GetFraction() * (Length - Burn);
	const double Progress = (Into - Start) / Burn;
	const float Yaw = Random.FRandRange(0.f, 360.f);
	const float Height = Random.FRandRange(25.f, 75.f);
	const float Travel = Random.FRandRange(12.f, 32.f);
	const float Heading = Random.FRandRange(-60.f, 60.f);
	const float Bright = Random.FRandRange(0.35f, 1.f);
	if (Progress <= 0.0 || Progress >= 1.0)
	{
		return Out;
	}
	Out.From = FRotator(Height, Yaw, 0.f).Vector();
	Out.To = FRotator(FMath::Max(8.f, Height - Travel * FMath::Cos(FMath::DegreesToRadians(Heading))), Yaw + Travel * FMath::Sin(FMath::DegreesToRadians(Heading)), 0.f).Vector();
	Out.Progress = static_cast<float>(Progress);
	Out.Brightness = Bright * FMath::Sin(UE_PI * FMath::Sqrt(Out.Progress));
	return Out;
}

float FDASkyShow::LightningAt(const FDASkyShowRules& Rules, double Clock, float Storminess)
{
	constexpr double Length = 1.5;
	int64 Window = 0;
	double Into = 0.0;
	if (Storminess <= 0.f || !DASkyShowPrivate::Split(Clock, Length, Window, Into))
	{
		return 0.f;
	}
	FRandomStream Random = DASkyShowPrivate::Stream(Window, 15485863u);
	if (Random.GetFraction() >= Rules.FlashesPerMinute * FMath::Min(Storminess, 1.f) * Length / 60.0)
	{
		return 0.f;
	}
	// A strike is a few quick strokes down the same path, each fading in a moment.
	const float Strength = Random.FRandRange(0.4f, 1.f);
	const int32 Strokes = Random.RandRange(1, 3);
	double At = Random.FRandRange(0.f, 0.5f);
	float Light = 0.f;
	for (int32 Index = 0; Index < Strokes; ++Index)
	{
		const double Since = Into - At;
		if (Since >= 0.0)
		{
			Light = FMath::Max(Light, Strength * static_cast<float>(FMath::Exp(-Since * 11.0)));
		}
		At += Random.FRandRange(0.08f, 0.22f);
	}
	// Always dark by the end of the window, so one strike never cuts off into the next.
	return Light * static_cast<float>(FMath::Clamp((Length - Into) / 0.3, 0.0, 1.0));
}

FDAGroundCover FDASkyShow::Weather(const FDASkyShowRules& Rules, const FDAGroundCover& Ground, const FDAWeatherLook& Look, EDASeason Season, float Daylight, float WorldHours)
{
	FDAGroundCover Out = Ground;
	if (!FMath::IsFinite(WorldHours) || WorldHours <= 0.f)
	{
		return Out;
	}
	const float Fall = Look.Snow * WorldHours / FMath::Max(0.1f, Rules.SnowSettleHours);
	const float Warmth = DASkyShowPrivate::MeltSpeed(Season) * FMath::Lerp(0.4f, 1.f, FMath::Clamp(Daylight * Look.Sunlight, 0.f, 1.f)) + 2.f * Look.Rain;
	const float Melt = FMath::Min(Out.Snow + Fall, Look.Snow > 0.05f ? 0.f : Warmth * WorldHours / FMath::Max(0.1f, Rules.SnowMeltHours));
	Out.Snow = FMath::Clamp(Out.Snow + Fall - Melt, 0.f, 1.f);

	const float Soak = Look.Rain * WorldHours / FMath::Max(0.05f, Rules.SoakHours) + Melt * 2.f;
	const float Dry = Look.Rain > 0.05f ? 0.f : FMath::Lerp(0.25f, 1.f, FMath::Clamp(Look.Sunlight, 0.f, 1.f)) * WorldHours / FMath::Max(0.1f, Rules.DryHours);
	Out.Wet = FMath::Clamp(Out.Wet + Soak - Dry, 0.f, 1.f);
	return Out;
}

FDAGroundCover FDASkyShow::StartingGround(const FDAWeatherLook& Look, EDASeason Season)
{
	FDAGroundCover Out;
	Out.Snow = FMath::Clamp((Season == EDASeason::Winter ? 0.45f : 0.f) + Look.Snow * 0.5f, 0.f, 1.f);
	Out.Wet = FMath::Clamp(Look.Rain, 0.f, 1.f);
	return Out;
}

FVector4f FDASkyShow::SeasonShares(int32 DayOfYear, double DayFraction, int32 DaysPerYear)
{
	const double Year = FMath::Max(4, DaysPerYear);
	// Seasons are at their fullest in the middle of their quarter.
	const double Quarter = FMath::Frac((static_cast<double>(DayOfYear) + FMath::Clamp(DayFraction, 0.0, 1.0)) / Year) * 4.0 - 0.5;
	const double From = FMath::Floor(Quarter);
	const float Blend = static_cast<float>(FMath::SmoothStep(0.2, 0.8, Quarter - From));
	const int32 First = (static_cast<int32>(From) + 4) % 4;
	FVector4f Out(0.f, 0.f, 0.f, 0.f);
	Out[First] = 1.f - Blend;
	Out[(First + 1) % 4] = Blend;
	return Out;
}
