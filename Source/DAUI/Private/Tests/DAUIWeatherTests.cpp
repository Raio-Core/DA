// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the weather signs' pure helpers. No world or widget is needed.
// Run: Automation RunTests DA.UI.Weather

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIWeatherLogic.h"
#include "DAUIWeatherSettings.h"

namespace DAUIWeatherTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIWeatherLevelTest, "DA.UI.Weather.ColdLevels", DAUIWeatherTests::TestFlags)
bool FDAUIWeatherLevelTest::RunTest(const FString& Parameters)
{
	using DAUIWeatherLogic::EColdLevel;
	FDAUIWeatherSettings Settings;
	Settings.ChillyAt = 0.1f;
	Settings.ColdAt = 0.4f;
	Settings.FreezingAt = 0.8f;
	TestTrue(TEXT("Warm"), DAUIWeatherLogic::ColdLevel(Settings, 0.f) == EColdLevel::None);
	TestTrue(TEXT("Just under the first step"), DAUIWeatherLogic::ColdLevel(Settings, 0.09f) == EColdLevel::None);
	TestTrue(TEXT("Chilly"), DAUIWeatherLogic::ColdLevel(Settings, 0.1f) == EColdLevel::Chilly);
	TestTrue(TEXT("Cold"), DAUIWeatherLogic::ColdLevel(Settings, 0.4f) == EColdLevel::Cold);
	TestTrue(TEXT("Freezing"), DAUIWeatherLogic::ColdLevel(Settings, 1.f) == EColdLevel::Freezing);
	Settings.ChillyAt = 0.f;
	TestTrue(TEXT("A zero threshold still needs some cold"), DAUIWeatherLogic::ColdLevel(Settings, 0.f) == EColdLevel::None);
	TestFalse(TEXT("Levels have names"), DAUIWeatherLogic::ColdLevelText(EColdLevel::Freezing).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIWeatherSignsTest, "DA.UI.Weather.Signs", DAUIWeatherTests::TestFlags)
bool FDAUIWeatherSignsTest::RunTest(const FString& Parameters)
{
	FDAUIWeatherSettings Settings;
	DAUIWeatherLogic::FSigns Signs = DAUIWeatherLogic::ResolveSigns(Settings, 0.f, 0.f, true, false);
	TestFalse(TEXT("A fire on a fine day shows nothing"), Signs.bCold || Signs.bWet || Signs.bHot);

	Signs = DAUIWeatherLogic::ResolveSigns(Settings, 0.5f, 0.5f, true, false);
	TestTrue(TEXT("Cold, wet and by a fire shows all three"), Signs.bCold && Signs.bWet && Signs.bHot);

	Signs = DAUIWeatherLogic::ResolveSigns(Settings, 0.f, 0.f, false, true);
	TestTrue(TEXT("A hot meal always shows"), Signs.bHot);

	Settings.bFireNeedsColdOrWet = false;
	TestTrue(TEXT("Fires can always show"), DAUIWeatherLogic::ResolveSigns(Settings, 0.f, 0.f, true, false).bHot);

	Settings.ColdSign.bShow = false;
	TestFalse(TEXT("A sign can be switched off"), DAUIWeatherLogic::ResolveSigns(Settings, 1.f, 0.f, false, false).bCold);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIWeatherFrostTest, "DA.UI.Weather.Frost", DAUIWeatherTests::TestFlags)
bool FDAUIWeatherFrostTest::RunTest(const FString& Parameters)
{
	FDAUIWeatherSettings Settings;
	Settings.FrostAt = 0.5f;
	Settings.FrostIntensity = 0.6f;
	Settings.BreathSeconds = 4.f;
	Settings.BreathStrength = 0.5f;
	const double BreathOut = 4.0 * 0.3;
	TestEqual(TEXT("None below the threshold"), DAUIWeatherLogic::FrostOpacity(Settings, 0.5f, BreathOut), 0.f);
	TestEqual(TEXT("Full at the end of a breath out"), DAUIWeatherLogic::FrostOpacity(Settings, 1.f, BreathOut), 0.6f, 0.01f);
	TestEqual(TEXT("Thinner between breaths"), DAUIWeatherLogic::FrostOpacity(Settings, 1.f, 0.0), 0.3f, 0.01f);
	Settings.BreathStrength = 0.f;
	TestEqual(TEXT("Steady without breathing"), DAUIWeatherLogic::FrostOpacity(Settings, 1.f, 0.0), 0.6f, 0.01f);
	Settings.bShowFrost = false;
	TestEqual(TEXT("Switched off"), DAUIWeatherLogic::FrostOpacity(Settings, 1.f, BreathOut), 0.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
