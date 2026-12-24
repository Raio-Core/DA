// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Living stations: the flicker, where parts sit on a station, accent timing and what ships by default.
// Run: filter "DA.Gameplay.Art.StationLife".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Art/DAStationLifeRules.h"
#include "Art/DAStationLifeSettings.h"
#include "Math/RandomStream.h"

namespace DAStationLifeTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStationLifeFlickerTest, "DA.Gameplay.Art.StationLife.Flicker", DAStationLifeTests::TestFlags)
bool FDAStationLifeFlickerTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("No flicker is steady"), FDAStationLifeRules::Flicker(12.3, 7u, 0.f, 6.f), 1.f);

	float Lowest = 10.f;
	float Highest = 0.f;
	float Biggest = 0.f;
	float Previous = FDAStationLifeRules::Flicker(0.0, 42u, 0.4f, 6.f);
	for (int32 Step = 1; Step <= 2000; ++Step)
	{
		const float Now = FDAStationLifeRules::Flicker(Step * 0.05, 42u, 0.4f, 6.f);
		Lowest = FMath::Min(Lowest, Now);
		Highest = FMath::Max(Highest, Now);
		Biggest = FMath::Max(Biggest, FMath::Abs(Now - Previous));
		Previous = Now;
	}
	TestTrue(TEXT("Never below 1 - Amount"), Lowest >= 0.6f - KINDA_SMALL_NUMBER);
	TestTrue(TEXT("Never above 1 + Amount / 2"), Highest <= 1.2f + KINDA_SMALL_NUMBER);
	TestTrue(TEXT("It actually moves"), Highest - Lowest > 0.2f);
	TestTrue(TEXT("Smooth: no jump of half the range in one pulse"), Biggest < 0.3f);

	TestEqual(TEXT("Same seed, same time, same value"), FDAStationLifeRules::Flicker(3.21, 99u, 0.3f, 7.f), FDAStationLifeRules::Flicker(3.21, 99u, 0.3f, 7.f));
	bool bSeedsDiffer = false;
	for (int32 Step = 0; Step < 50 && !bSeedsDiffer; ++Step)
	{
		bSeedsDiffer = !FMath::IsNearlyEqual(FDAStationLifeRules::Flicker(Step * 0.1, 1u, 0.3f, 7.f), FDAStationLifeRules::Flicker(Step * 0.1, 2u, 0.3f, 7.f), 0.001f);
	}
	TestTrue(TEXT("Two forges do not pulse together"), bSeedsDiffer);
	TestEqual(TEXT("A name always gives the same seed"), FDAStationLifeRules::SeedFor(TEXT("Station_Forge_3")), FDAStationLifeRules::SeedFor(TEXT("Station_Forge_3")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStationLifeAnchorTest, "DA.Gameplay.Art.StationLife.Anchor", DAStationLifeTests::TestFlags)
bool FDAStationLifeAnchorTest::RunTest(const FString& Parameters)
{
	// A forge 2 m x 1 m x 1.5 m standing on its pivot.
	const FBox Forge(FVector(-100.0, -50.0, 0.0), FVector(100.0, 50.0, 150.0));
	TestEqual(TEXT("Origin is the pivot plus offset"), FDAStationLifeRules::AnchorPoint(Forge, EDAStationAnchor::Origin, FVector(0, 0, 5)), FVector(0, 0, 5));
	TestEqual(TEXT("Floor"), FDAStationLifeRules::AnchorPoint(Forge, EDAStationAnchor::Floor, FVector::ZeroVector), FVector(0, 0, 0));
	TestEqual(TEXT("Middle"), FDAStationLifeRules::AnchorPoint(Forge, EDAStationAnchor::Middle, FVector::ZeroVector), FVector(0, 0, 75));
	TestEqual(TEXT("Top, with a chimney offset"), FDAStationLifeRules::AnchorPoint(Forge, EDAStationAnchor::Top, FVector(0, 0, 40)), FVector(0, 0, 190));
	TestEqual(TEXT("An empty box falls back to the offset"), FDAStationLifeRules::AnchorPoint(FBox(ForceInit), EDAStationAnchor::Top, FVector(1, 2, 3)), FVector(1, 2, 3));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStationLifeAccentTest, "DA.Gameplay.Art.StationLife.Accent", DAStationLifeTests::TestFlags)
bool FDAStationLifeAccentTest::RunTest(const FString& Parameters)
{
	FRandomStream Stream(5);
	TestTrue(TEXT("0, 0 is a loop"), FDAStationLifeRules::IsLoop(FVector2D::ZeroVector));
	TestTrue(TEXT("A loop never schedules"), FDAStationLifeRules::NextAccentDelay(FVector2D::ZeroVector, Stream) < 0.f);
	for (int32 Step = 0; Step < 200; ++Step)
	{
		const float Delay = FDAStationLifeRules::NextAccentDelay(FVector2D(11.0, 4.0), Stream);
		if (!TestTrue(TEXT("Within the range, either order"), Delay >= 4.f && Delay <= 11.f))
		{
			break;
		}
	}
	TestTrue(TEXT("Never faster than four a second"), FDAStationLifeRules::NextAccentDelay(FVector2D(0.0, 0.01), Stream) >= 0.25f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAStationLifeDefaultsTest, "DA.Gameplay.Art.StationLife.Defaults", DAStationLifeTests::TestFlags)
bool FDAStationLifeDefaultsTest::RunTest(const FString& Parameters)
{
	const TArray<FDAStationLife> Defaults = UDAStationLifeSettings::MakeDefaultStations();
	const FDAStationLife* Forge = Defaults.FindByPredicate([](const FDAStationLife& Row) { return Row.MatchValue == TEXT("Station.Forge"); });
	const FDAStationLife* Hearth = Defaults.FindByPredicate([](const FDAStationLife& Row) { return Row.MatchValue == TEXT("Station.Hearth"); });
	TestTrue(TEXT("Forge ships with a light"), Forge && Forge->Light.bEnabled && Forge->Light.Intensity > 0.f);
	TestTrue(TEXT("Hearth ships with a light"), Hearth && Hearth->Light.bEnabled && Hearth->Light.Intensity > 0.f);
	for (const FDAStationLife& Row : Defaults)
	{
		TestEqual(TEXT("Default rows match on the station tag"), Row.MatchProperty, FName(TEXT("StationTag")));
		TestEqual(TEXT("Default rows name the crafting station class"), Row.ActorClass.ToSoftObjectPath().ToString(), FString(TEXT("/Script/DAGameplay.DACraftingStation")));
		TestTrue(TEXT("Default rows need no asset"), Row.Effects.IsEmpty() && Row.Sounds.IsEmpty());
	}
	return true;
}

#endif
