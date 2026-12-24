// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the settings screen's pure helpers and the saved hotkeys. No world or widget is needed.
// Run: Window > Test Automation, filter "DA.UI.Settings".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAGraphicsPresets.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUISettingsGraphicsDetectTest, "DA.UI.Settings.Graphics.Detect", DAUISettingsTests::TestFlags)
bool FDAUISettingsGraphicsDetectTest::RunTest(const FString& Parameters)
{
	// The built-in values, whatever the project's asset says.
	const UDAGraphicsPresets* Presets = NewObject<UDAGraphicsPresets>();
	auto Pick = [Presets](const TCHAR* Gpu, float VideoGB, float MemoryGB, int32 Cores)
	{
		FDAHardware Hardware;
		Hardware.GpuName = Gpu;
		Hardware.VideoMemoryGB = VideoGB;
		Hardware.MemoryGB = MemoryGB;
		Hardware.Cores = Cores;
		const int32 Index = Presets->PickFor(Hardware);
		return Presets->Presets.IsValidIndex(Index) ? Presets->Presets[Index].Id.ToString() : FString(TEXT("none"));
	};
	TestEqual(TEXT("the floor: GTX 1060, 8 GB"), Pick(TEXT("NVIDIA GeForce GTX 1060 6GB"), 5.9f, 7.9f, 4), FString(TEXT("Low")));
	TestEqual(TEXT("GTX 1060 with more memory"), Pick(TEXT("NVIDIA GeForce GTX 1060 6GB"), 5.9f, 15.9f, 8), FString(TEXT("Low")));
	TestEqual(TEXT("RTX 2080 Super laptop, 16 GB"), Pick(TEXT("NVIDIA GeForce RTX 2080 Super with Max-Q Design"), 7.8f, 15.8f, 6), FString(TEXT("High")));
	TestEqual(TEXT("integrated Intel"), Pick(TEXT("Intel(R) UHD Graphics 630"), 0.125f, 15.8f, 6), FString(TEXT("Potato")));
	TestEqual(TEXT("integrated AMD with 4 GB set aside"), Pick(TEXT("AMD Radeon(TM) Graphics"), 4.f, 12.f, 8), FString(TEXT("Potato")));
	TestEqual(TEXT("as much memory as a 2080, but older"), Pick(TEXT("NVIDIA GeForce GTX 1080"), 7.9f, 31.9f, 8), FString(TEXT("Medium")));
	TestEqual(TEXT("RX 580 at the end of the name"), Pick(TEXT("Radeon RX 580"), 7.9f, 31.9f, 8), FString(TEXT("Medium")));
	TestEqual(TEXT("new and large"), Pick(TEXT("NVIDIA GeForce RTX 4080"), 15.6f, 31.9f, 12), FString(TEXT("Ultra")));
	TestEqual(TEXT("good card, weak processor"), Pick(TEXT("NVIDIA GeForce RTX 4080"), 15.6f, 31.9f, 2), FString(TEXT("Potato")));
	TestEqual(TEXT("card says nothing"), Pick(TEXT(""), 0.f, 31.9f, 8), FString(TEXT("Low")));

	UDAGraphicsPresets* Empty = NewObject<UDAGraphicsPresets>();
	Empty->Presets.Reset();
	TestEqual(TEXT("no presets"), Empty->PickFor(FDAHardware()), static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUISettingsGraphicsPresetsTest, "DA.UI.Settings.Graphics.Presets", DAUISettingsTests::TestFlags)
bool FDAUISettingsGraphicsPresetsTest::RunTest(const FString& Parameters)
{
	const UDAGraphicsPresets* Presets = NewObject<UDAGraphicsPresets>();
	TestEqual(TEXT("five presets"), Presets->Presets.Num(), 5);
	for (int32 i = 0; i < Presets->Presets.Num(); ++i)
	{
		const FString Name = Presets->Presets[i].Id.ToString();
		FDAGraphicsChoices Choices = Presets->ChoicesOf(i);
		TestEqual(*FString::Printf(TEXT("%s is found again"), *Name), Presets->Find(Choices), i);
		TestTrue(*FString::Printf(TEXT("%s keeps the performance savings"), *Name), Choices.bPerformanceSavings);
		if (i > 0)
		{
			const FDAGraphicsChoices Lighter = Presets->ChoicesOf(i - 1);
			for (int32 Level = 0; Level < FDAGraphicsLevels::Num; ++Level)
			{
				TestTrue(*FString::Printf(TEXT("%s, setting %d is no lower than the preset before"), *Name, Level), Choices.Levels[Level] >= Lighter.Levels[Level]);
			}
		}
		Choices.Levels[1] = 4;
		TestEqual(*FString::Printf(TEXT("%s with cinematic shadows is Custom"), *Name), Presets->Find(Choices), static_cast<int32>(INDEX_NONE));
	}

	TestEqual(TEXT("FSR full"), UDAGraphicsPresets::FsrQualityMode(100.f), 0);
	TestEqual(TEXT("FSR quality"), UDAGraphicsPresets::FsrQualityMode(65.f), 1);
	TestEqual(TEXT("FSR balanced"), UDAGraphicsPresets::FsrQualityMode(60.f), 2);
	TestEqual(TEXT("FSR performance"), UDAGraphicsPresets::FsrQualityMode(50.f), 3);

	const TArray<float> Capped = { 30.f, 60.f };
	TestEqual(TEXT("no unlimited entry: the last one"), DAUISettingsLogic::FrameLimitIndex(Capped, 0.f), 1);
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
