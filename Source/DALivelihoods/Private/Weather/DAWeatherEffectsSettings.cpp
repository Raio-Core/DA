// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Weather/DAWeatherEffectsSettings.h"

bool FDAWeatherLand::Contains(const FVector& Location) const
{
	if (Radii.X <= 0.0 || Radii.Y <= 0.0)
	{
		return false;
	}
	return FMath::Square((Location.X - Center.X) / Radii.X) + FMath::Square((Location.Y - Center.Y) / Radii.Y) <= 1.0;
}

UDAWeatherEffectsSettings::UDAWeatherEffectsSettings()
{
	// Biome, degrees C, wetting, aim, snow slowing, senses.
	Biomes = {
		FDABiomeWeather(TEXT("heartland"), 0.f),
		FDABiomeWeather(TEXT("downs"), 0.f, 1.f, 1.1f),
		FDABiomeWeather(TEXT("moor"), -2.f, 1.1f, 1.2f, 1.1f),
		FDABiomeWeather(TEXT("mountain"), -7.f, 1.f, 1.3f, 1.4f),
		FDABiomeWeather(TEXT("steppe"), -1.f, 1.f, 1.3f),
		FDABiomeWeather(TEXT("coast"), 1.f, 1.2f, 1.3f, 0.7f),
		FDABiomeWeather(TEXT("marsh"), 0.f, 1.4f, 1.f, 1.2f, 1.2f),
		FDABiomeWeather(TEXT("rootwood"), 1.f, 0.7f, 0.7f, 0.8f, 1.2f),
		FDABiomeWeather(TEXT("redwaste"), 5.f, 0.8f, 1.f, 0.5f),
		FDABiomeWeather(TEXT("rootrot"), 0.f, 1.2f, 1.f, 1.f, 1.3f),
	};

	const auto AddLand = [this](const TCHAR* Id, const TCHAR* Biome, double X, double Y, double RadiusX, double RadiusY)
	{
		Lands.Emplace(FName(Id), FName(Biome), FVector2D(X, Y), FVector2D(RadiusX, RadiusY));
	};
	AddLand(TEXT("Region_AshenWaste"), TEXT("rootrot"), 60000, 20000, 45000, 45000);
	AddLand(TEXT("Region_RootwoodHeart"), TEXT("rootrot"), -133000, -119000, 26000, 23000);
	AddLand(TEXT("Region_GreatMarsh"), TEXT("marsh"), -238000, -42000, 90000, 72000);
	AddLand(TEXT("Region_Rootwood"), TEXT("rootwood"), -139500, -112000, 76000, 66000);
	AddLand(TEXT("Region_RedWaste"), TEXT("redwaste"), -10000, -315000, 420000, 80000);
	AddLand(TEXT("Region_WidowCoast"), TEXT("coast"), -325000, 30000, 33000, 190000);
	AddLand(TEXT("Region_IronPeaks"), TEXT("mountain"), -190000, 310000, 230000, 100000);
	AddLand(TEXT("Region_CairnHills"), TEXT("mountain"), 150000, 300000, 170000, 90000);
	AddLand(TEXT("Region_WolfbackHills"), TEXT("mountain"), 330000, 240000, 90000, 80000);
	AddLand(TEXT("Region_CoinswornDowns"), TEXT("downs"), -45000, -170000, 125000, 76000);
	AddLand(TEXT("Region_LongwaterVale"), TEXT("heartland"), -125000, 50000, 150000, 120000);
	AddLand(TEXT("Region_BellwardMoor"), TEXT("moor"), 50000, 70000, 100000, 120000);
	AddLand(TEXT("Region_SaltgrassSteppe"), TEXT("steppe"), 290000, -30000, 190000, 230000);

	LandLevels = {FName(TEXT("Lvl_SunderedReach"))};
}

const FDAWeatherLand* UDAWeatherEffectsSettings::FindLand(const FVector& Location) const
{
	return Lands.FindByPredicate([&Location](const FDAWeatherLand& Land) { return Land.Contains(Location); });
}

FDAWeatherEffectRules UDAWeatherEffectsSettings::MakeRules(FName Biome) const
{
	const FDABiomeWeather* Found = Biomes.FindByPredicate([Biome](const FDABiomeWeather& Entry) { return Entry.Biome == Biome; });
	return Found ? Found->Apply(Rules) : Rules;
}
