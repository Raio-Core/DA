// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

struct FDAUIWeatherSettings;

/** Pure helpers for the weather signs on the HUD, testable without a world. Chill and wetness are 0..1. */
namespace DAUIWeatherLogic
{
	enum class EColdLevel : uint8 { None, Chilly, Cold, Freezing };

	/** The worst level whose threshold Chill reaches. Below ChillyAt is None, whatever the other thresholds say. */
	DAUI_API EColdLevel ColdLevel(const FDAUIWeatherSettings& Settings, float Chill);
	DAUI_API FText ColdLevelText(EColdLevel Level);
	DAUI_API FLinearColor ColdLevelColor(const FDAUIWeatherSettings& Settings, EColdLevel Level);

	/** Which signs are on. */
	struct FSigns
	{
		bool bCold = false;
		bool bWet = false;
		bool bHot = false;
	};
	DAUI_API FSigns ResolveSigns(const FDAUIWeatherSettings& Settings, float Chill, float Wetness, bool bNearFire, bool bHotFood);

	/** 0..1: how far out the breath is at Seconds. A quick breath out, then a slow fade. */
	DAUI_API float Breath(double Seconds, float BreathSeconds);

	/** 0..1: how far frost has set in, before breathing. 0 at FrostAt and below, 1 when fully cold. */
	DAUI_API float FrostAmount(const FDAUIWeatherSettings& Settings, float Chill);

	/** Opacity of the frost at the screen edge. */
	DAUI_API float FrostOpacity(const FDAUIWeatherSettings& Settings, float Chill, double Seconds);
}
