// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIWeatherLogic.h"

#include "DAUIWeatherSettings.h"

#define LOCTEXT_NAMESPACE "DAUIWeather"

namespace DAUIWeatherLogic
{
	EColdLevel ColdLevel(const FDAUIWeatherSettings& Settings, float Chill)
	{
		if (Chill <= 0.f || Chill < Settings.ChillyAt)
		{
			return EColdLevel::None;
		}
		if (Chill >= Settings.FreezingAt)
		{
			return EColdLevel::Freezing;
		}
		return Chill >= Settings.ColdAt ? EColdLevel::Cold : EColdLevel::Chilly;
	}

	FText ColdLevelText(EColdLevel Level)
	{
		switch (Level)
		{
		case EColdLevel::Chilly:   return LOCTEXT("Chilly", "Chilly");
		case EColdLevel::Cold:     return LOCTEXT("Cold", "Cold");
		case EColdLevel::Freezing: return LOCTEXT("Freezing", "Freezing");
		default:                   return FText::GetEmpty();
		}
	}

	FLinearColor ColdLevelColor(const FDAUIWeatherSettings& Settings, EColdLevel Level)
	{
		switch (Level)
		{
		case EColdLevel::Freezing: return Settings.FreezingColor;
		case EColdLevel::Cold:     return Settings.ColdColor;
		default:                   return Settings.ChillyColor;
		}
	}

	FSigns ResolveSigns(const FDAUIWeatherSettings& Settings, float Chill, float Wetness, bool bNearFire, bool bHotFood)
	{
		const bool bIsCold = ColdLevel(Settings, Chill) != EColdLevel::None;
		const bool bIsWet = Wetness > 0.f && Wetness >= Settings.WetAt;
		FSigns Signs;
		Signs.bCold = Settings.ColdSign.bShow && bIsCold;
		Signs.bWet = Settings.WetSign.bShow && bIsWet;
		Signs.bHot = Settings.HotSign.bShow && (bHotFood || (bNearFire && (bIsCold || bIsWet || !Settings.bFireNeedsColdOrWet)));
		return Signs;
	}

	float Breath(double Seconds, float BreathSeconds)
	{
		constexpr float OutShare = 0.3f;
		const float Phase = static_cast<float>(FMath::Frac(Seconds / FMath::Max(0.5f, BreathSeconds)));
		return Phase < OutShare
			? FMath::SmoothStep(0.f, 1.f, Phase / OutShare)
			: 1.f - FMath::SmoothStep(0.f, 1.f, (Phase - OutShare) / (1.f - OutShare));
	}

	float FrostAmount(const FDAUIWeatherSettings& Settings, float Chill)
	{
		if (!Settings.bShowFrost)
		{
			return 0.f;
		}
		const float Start = FMath::Clamp(Settings.FrostAt, 0.f, 0.99f);
		return FMath::Clamp((Chill - Start) / (1.f - Start), 0.f, 1.f);
	}

	float FrostOpacity(const FDAUIWeatherSettings& Settings, float Chill, double Seconds)
	{
		const float Fade = 1.f - FMath::Clamp(Settings.BreathStrength, 0.f, 1.f) * (1.f - Breath(Seconds, Settings.BreathSeconds));
		return FrostAmount(Settings, Chill) * FMath::Clamp(Settings.FrostIntensity, 0.f, 1.f) * Fade;
	}
}

#undef LOCTEXT_NAMESPACE
