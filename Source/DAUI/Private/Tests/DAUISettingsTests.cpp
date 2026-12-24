// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the settings screen's pure helpers and the saved hotkeys. No world or widget is needed.
// Run: Window > Test Automation, filter "DA.UI.Settings".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUISettingsLogic.h"
#include "DAUIUserPrefs.h"
#include "InputCoreTypes.h"

namespace DAUISettingsTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUISettingsCycleTest, "DA.UI.Settings.CycleAndStep", DAUISettingsTests::TestFlags)
bool FDAUISettingsCycleTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("cycle forward"), DAUISettingsLogic::Cycle(1, 1, 3), 2);
	TestEqual(TEXT("cycle wraps up"), DAUISettingsLogic::Cycle(2, 1, 3), 0);
	TestEqual(TEXT("cycle wraps down"), DAUISettingsLogic::Cycle(0, -1, 3), 2);
	TestEqual(TEXT("cycle empty"), DAUISettingsLogic::Cycle(4, 1, 0), 0);
	TestEqual(TEXT("step stops at top"), DAUISettingsLogic::Step(4, 1, 5), 4);
	TestEqual(TEXT("step stops at bottom"), DAUISettingsLogic::Step(0, -1, 5), 0);
	TestEqual(TEXT("step from custom (-1) up"), DAUISettingsLogic::Step(-1, 1, 5), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUISettingsVolumeTest, "DA.UI.Settings.Volume", DAUISettingsTests::TestFlags)
bool FDAUISettingsVolumeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("up a tenth"), DAUISettingsLogic::StepVolume(0.5f, 1), 0.6f);
	TestEqual(TEXT("snaps odd values"), DAUISettingsLogic::StepVolume(0.47f, 1), 0.6f);
	TestEqual(TEXT("clamps high"), DAUISettingsLogic::StepVolume(1.f, 1), 1.f);
	TestEqual(TEXT("clamps low"), DAUISettingsLogic::StepVolume(0.f, -1), 0.f);
	TestEqual(TEXT("NaN treated as silent"), DAUISettingsLogic::StepVolume(NAN, 1), 0.1f);
	TestEqual(TEXT("percent text"), DAUISettingsLogic::Percent(0.8f).ToString(), FString(TEXT("80%")));
	TestEqual(TEXT("percent clamps"), DAUISettingsLogic::Percent(3.f).ToString(), FString(TEXT("100%")));
	TestEqual(TEXT("render scale steps by 5"), DAUISettingsLogic::StepResolutionScale(100.f, -1), 95.f);
	TestEqual(TEXT("render scale floor"), DAUISettingsLogic::StepResolutionScale(50.f, -1), 50.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUISettingsListsTest, "DA.UI.Settings.Lists", DAUISettingsTests::TestFlags)
bool FDAUISettingsListsTest::RunTest(const FString& Parameters)
{
	const TArray<float>& Limits = DAUISettingsLogic::FrameLimits();
	TestEqual(TEXT("unlimited maps to the 0 entry"), Limits[DAUISettingsLogic::FrameLimitIndex(0.f)], 0.f);
	TestEqual(TEXT("62 fps rounds to 60"), Limits[DAUISettingsLogic::FrameLimitIndex(62.f)], 60.f);
	TestEqual(TEXT("unlimited name"), DAUISettingsLogic::FrameLimitName(0.f).ToString(), FString(TEXT("Unlimited")));

	const TArray<FIntPoint> Res = { FIntPoint(1280, 720), FIntPoint(1920, 1080), FIntPoint(2560, 1440) };
	TestEqual(TEXT("exact resolution"), DAUISettingsLogic::ResolutionIndex(Res, FIntPoint(1920, 1080)), 1);
	TestEqual(TEXT("nearest resolution"), DAUISettingsLogic::ResolutionIndex(Res, FIntPoint(1900, 1000)), 1);
	TestEqual(TEXT("empty list"), DAUISettingsLogic::ResolutionIndex(TArray<FIntPoint>(), FIntPoint(1, 1)), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("resolution text has no grouping"), DAUISettingsLogic::ResolutionName(FIntPoint(1920, 1080)).ToString(), FString(TEXT("1920 x 1080")));
	TestEqual(TEXT("custom quality name"), DAUISettingsLogic::QualityName(-1).ToString(), FString(TEXT("Custom")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUISettingsHotkeysTest, "DA.UI.Settings.Hotkeys", DAUISettingsTests::TestFlags)
bool FDAUISettingsHotkeysTest::RunTest(const FString& Parameters)
{
	// A fresh object, not the class default, so the player's saved keys are untouched.
	UDAUIUserPrefs* Prefs = NewObject<UDAUIUserPrefs>();
	Prefs->ResetHotkeys();
	TestEqual(TEXT("default interact"), Prefs->GetHotkey(EDAUIHotkey::Interact), EKeys::E);
	TestEqual(TEXT("default quests"), Prefs->GetHotkey(EDAUIHotkey::Quests), EKeys::L);
	TestEqual(TEXT("default steal"), Prefs->GetHotkey(EDAUIHotkey::Steal), EKeys::G);

	Prefs->SetHotkey(EDAUIHotkey::Map, EKeys::K);
	TestEqual(TEXT("rebound"), Prefs->GetHotkey(EDAUIHotkey::Map), EKeys::K);

	// Taking a key another hotkey uses swaps them, so no key opens two screens.
	Prefs->SetHotkey(EDAUIHotkey::Market, EKeys::I);
	TestEqual(TEXT("market took I"), Prefs->GetHotkey(EDAUIHotkey::Market), EKeys::I);
	TestEqual(TEXT("character got B"), Prefs->GetHotkey(EDAUIHotkey::Character), EKeys::B);

	Prefs->Hotkeys.Reset();
	TestEqual(TEXT("missing entries fall back"), Prefs->GetHotkey(EDAUIHotkey::Bounties), EKeys::J);

	TestFalse(TEXT("Escape is reserved"), DAUISettingsLogic::IsBindableKey(EKeys::Escape));
	TestFalse(TEXT("mouse axis refused"), DAUISettingsLogic::IsBindableKey(EKeys::MouseX));
	TestTrue(TEXT("letter allowed"), DAUISettingsLogic::IsBindableKey(EKeys::K));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
