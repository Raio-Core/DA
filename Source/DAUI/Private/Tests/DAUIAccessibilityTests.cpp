// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUISettings.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace DAUIAccessibilityTests
{
	static constexpr EAutomationTestFlags TestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIAccessibilityPaletteTest, "DA.UI.Accessibility.ColorBlindPalettes", DAUIAccessibilityTests::TestFlags)
bool FDAUIAccessibilityPaletteTest::RunTest(const FString& Parameters)
{
	const UDAUISettings* Defaults = GetDefault<UDAUISettings>();
	TestNotNull(TEXT("UDAUISettings defaults exist"), Defaults);
	if (Defaults)
	{
		TestTrue(TEXT("Bark subtitles enabled by default"), Defaults->bShowBarkSubtitles);
		TestEqual(TEXT("Default UI text scale is 1.0"), Defaults->UiTextScale, 1.0f);
	}

	const EDAColorBlindMode Modes[] = {
		EDAColorBlindMode::Default,
		EDAColorBlindMode::Deuteranopia,
		EDAColorBlindMode::Protanopia,
		EDAColorBlindMode::Tritanopia,
		EDAColorBlindMode::HighContrast
	};

	for (const EDAColorBlindMode Mode : Modes)
	{
		const FLinearColor Safe = UDAUISettings::GetZoneRiskColor(EDAZoneRiskTier::Safe, Mode);
		const FLinearColor Partial = UDAUISettings::GetZoneRiskColor(EDAZoneRiskTier::Partial, Mode);
		const FLinearColor Full = UDAUISettings::GetZoneRiskColor(EDAZoneRiskTier::Full, Mode);
		const FLinearColor Enemy = UDAUISettings::GetEnemyMarkerColor(Mode);

		TestFalse(TEXT("Safe and Partial differ"), Safe.Equals(Partial, 0.01f));
		TestFalse(TEXT("Partial and Full differ"), Partial.Equals(Full, 0.01f));
		TestFalse(TEXT("Safe and Full differ"), Safe.Equals(Full, 0.01f));
		TestTrue(TEXT("Enemy marker has full opacity"), Enemy.A >= 0.99f);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
