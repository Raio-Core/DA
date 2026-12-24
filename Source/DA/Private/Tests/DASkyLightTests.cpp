// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// How weather and moods share the sun and the fog. Run: Automation RunTests DA.Sky

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DASkyLight.h"
#include "World/DAWeather.h"
#include "World/DAWorldTime.h"

namespace DASkyLightTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	static FDASkyState Hour(float Daylight, EDADayPhase Phase, float Moon = 1.f)
	{
		FDASkyState Sky;
		Sky.Daylight = Daylight;
		Sky.Phase = Phase;
		Sky.MoonIllumination = Moon;
		return Sky;
	}

	static FDASkyMood Mood(float Light, float Fog, float Weight)
	{
		FDASkyMood Out;
		Out.Look.LightIntensity = Light;
		Out.Look.LightColor = FLinearColor(0.33f, 0.44f, 0.46f);
		Out.Look.FogDensity = Fog;
		Out.Weight = Weight;
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkyLightWeatherTest, "DA.Sky.Weather", DASkyLightTests::Flags)
bool FDASkyLightWeatherTest::RunTest(const FString& Parameters)
{
	using namespace DASkyLightTests;
	const FDASkyLightRules Rules;
	const FDAWeatherLook Clear = FDAWeatherLook::Default(EDAWeatherState::Clear);
	const FDAWeatherLook Storm = FDAWeatherLook::Default(EDAWeatherState::Storm);

	const FDASkyLook Noon = FDASkyLight::FromWeather(Rules, Hour(1.f, EDADayPhase::Day), Clear);
	TestEqual(TEXT("Clear noon is the full sun"), Noon.LightIntensity, Rules.SunIntensity, 0.001f);
	TestEqual(TEXT("Clear noon has clear-weather fog"), Noon.FogDensity, Rules.ClearFogDensity, 0.0001f);

	const FDASkyLook Stormy = FDASkyLight::FromWeather(Rules, Hour(1.f, EDADayPhase::Day), Storm);
	TestTrue(TEXT("A storm dims the sun"), Stormy.LightIntensity < Noon.LightIntensity);
	TestTrue(TEXT("A storm thickens the fog"), Stormy.FogDensity > Noon.FogDensity);

	const FDASkyLook FullMoon = FDASkyLight::FromWeather(Rules, Hour(0.f, EDADayPhase::Night, 1.f), Clear);
	const FDASkyLook NewMoon = FDASkyLight::FromWeather(Rules, Hour(0.f, EDADayPhase::Night, 0.f), Clear);
	TestEqual(TEXT("A clear full moon"), FullMoon.LightIntensity, Rules.MoonIntensity, 0.001f);
	TestEqual(TEXT("A new moon leaves the least light"), NewMoon.LightIntensity, Rules.MinMoonIntensity, 0.001f);
	TestEqual(TEXT("Dusk has its own colour"),
		FDASkyLight::FromWeather(Rules, Hour(0.5f, EDADayPhase::Dusk), Clear).LightColor, Rules.DawnAndDuskColor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkyLightDirectionTest, "DA.Sky.LightFromAbove", DASkyLightTests::Flags)
bool FDASkyLightDirectionTest::RunTest(const FString& Parameters)
{
	using namespace DASkyLightTests;
	const FDASkyLightRules Rules;
	const double Lowest = FMath::Sin(FMath::DegreesToRadians(static_cast<double>(Rules.MinNightLightElevation)));

	FDASkyState Noon = Hour(1.f, EDADayPhase::Day);
	Noon.SunDirection = FVector(0.6, 0.0, 0.8);
	TestEqual(TEXT("By day the light is the sun"), FDASkyLight::TowardsLight(Rules, Noon), Noon.SunDirection, 0.0001f);

	FDASkyState Night = Hour(0.f, EDADayPhase::Night);
	Night.MoonDirection = FVector(0.0, 0.6, 0.8);
	TestEqual(TEXT("A high moon lights from where it is"), FDASkyLight::TowardsLight(Rules, Night), Night.MoonDirection, 0.0001f);

	for (const FVector& Moon : {FVector(0.8, 0.0, -0.6), FVector(0.0, 0.0, -1.0), FVector::ZeroVector})
	{
		Night.MoonDirection = Moon;
		const FVector Light = FDASkyLight::TowardsLight(Rules, Night);
		TestTrue(TEXT("Without a moon in the sky the light still comes from above"), FMath::IsNearlyEqual(Light.Z, Lowest, 0.0001) && Light.IsNormalized());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkyLightMoodTest, "DA.Sky.MoodOverWeather", DASkyLightTests::Flags)
bool FDASkyLightMoodTest::RunTest(const FString& Parameters)
{
	using namespace DASkyLightTests;
	FDASkyLightRules Rules;
	const FDAWeatherLook Clear = FDAWeatherLook::Default(EDAWeatherState::Clear);
	const FDAWeatherLook Storm = FDAWeatherLook::Default(EDAWeatherState::Storm);
	const FDASkyState Midnight = Hour(0.f, EDADayPhase::Night);
	const FDASkyLook ClearNight = FDASkyLight::FromWeather(Rules, Midnight, Clear);
	const FDASkyLook StormNight = FDASkyLight::FromWeather(Rules, Midnight, Storm);
	const FDASkyMood Night = Mood(2.5f, 0.04f, 1.f);

	const FDASkyLook None = FDASkyLight::ApplyMood(Rules, 0.f, StormNight, FDASkyMood());
	TestEqual(TEXT("No mood leaves the light alone"), None.LightIntensity, StormNight.LightIntensity, 0.0001f);
	TestEqual(TEXT("No mood leaves the fog alone"), None.FogDensity, StormNight.FogDensity, 0.0001f);
	TestTrue(TEXT("No mood leaves the colour alone"), None.LightColor.Equals(StormNight.LightColor));

	const FDASkyLook Look = FDASkyLight::ApplyMood(Rules, 0.f, ClearNight, Night);
	TestEqual(TEXT("A clear full moon gives the mood's own light"), Look.LightIntensity, 2.5f, 0.001f);
	TestEqual(TEXT("And its own fog"), Look.FogDensity, 0.04f, 0.0001f);
	TestTrue(TEXT("And its own colour"), Look.LightColor.Equals(Night.Look.LightColor));

	const FDASkyLook Stormy = FDASkyLight::ApplyMood(Rules, 0.f, StormNight, Night);
	TestTrue(TEXT("A storm still darkens the mood"), Stormy.LightIntensity < Look.LightIntensity);
	TestTrue(TEXT("A storm still thickens its fog"), Stormy.FogDensity > Look.FogDensity);

	const FDASkyLook Noon = FDASkyLight::FromWeather(Rules, Hour(1.f, EDADayPhase::Day), Clear);
	TestEqual(TEXT("Rootrot at a clear noon gives its own light too"),
		FDASkyLight::ApplyMood(Rules, 1.f, Noon, Mood(2.5f, 0.12f, 1.f)).LightIntensity, 2.5f, 0.001f);
	TestTrue(TEXT("Fog never goes below nothing"), FDASkyLight::ApplyMood(Rules, 1.f, Noon, Mood(2.5f, 0.f, 1.f)).FogDensity >= 0.f);

	Rules.bWeatherShowsThroughMoods = false;
	const FDASkyLook Fixed = FDASkyLight::ApplyMood(Rules, 0.f, StormNight, Night);
	TestEqual(TEXT("Switched off, a storm does not dim the mood"), Fixed.LightIntensity, 2.5f, 0.001f);
	TestEqual(TEXT("Switched off, a storm does not thicken it"), Fixed.FogDensity, 0.04f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkyLightLayersTest, "DA.Sky.MoodLayers", DASkyLightTests::Flags)
bool FDASkyLightLayersTest::RunTest(const FString& Parameters)
{
	using namespace DASkyLightTests;
	const FDASkyLightRules Rules;
	const FDASkyLook Base = FDASkyLight::FromWeather(Rules, Hour(0.3f, EDADayPhase::Dusk), FDAWeatherLook::Default(EDAWeatherState::Rain));
	const FDASkyMood Night = Mood(2.5f, 0.04f, 0.7f);
	FDASkyMood Rootrot = Mood(2.f, 0.12f, 0.4f);
	Rootrot.Look.LightColor = FLinearColor(0.45f, 0.40f, 0.25f);

	const FDASkyMood Both = Night.Under(Rootrot.Look, Rootrot.Weight);
	const FDASkyLook Once = FDASkyLight::ApplyMood(Rules, 0.3f, Base, Both);
	TestEqual(TEXT("The weather keeps what neither mood covers"), Both.Weight, 1.f - 0.3f * 0.6f, 0.0001f);

	const FLinearColor InTurn = FMath::Lerp(FMath::Lerp(Base.LightColor, Night.Look.LightColor, Night.Weight), Rootrot.Look.LightColor, Rootrot.Weight);
	TestTrue(TEXT("Together tints like one after the other"), Once.LightColor.Equals(InTurn, 0.001f));

	TestEqual(TEXT("A mood in full hides the one under it"), Night.Under(Rootrot.Look, 1.f).Look.LightIntensity, 2.f, 0.0001f);
	TestEqual(TEXT("No mood at all weighs nothing"), FDASkyMood().Under(Rootrot.Look, 0.f).Weight, 0.f);
	return true;
}

#endif
