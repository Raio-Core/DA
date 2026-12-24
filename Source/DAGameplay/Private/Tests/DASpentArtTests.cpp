// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Spent-state art: when a state reads as spent, how a row is placed, and that the shipped rows still name real
// classes, properties and events (so a rename in gameplay code fails here, not silently in play).
// Run: filter "DA.Gameplay.Art.Spent".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Art/DASpentArtRules.h"
#include "Art/DASpentArtSettings.h"
#include "Art/DAStationLifeSettings.h"
#include "GameFramework/Actor.h"
#include "UObject/UnrealType.h"

namespace DASpentArtTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASpentArtStateTest, "DA.Gameplay.Art.Spent.State", DASpentArtTests::TestFlags)
bool FDASpentArtStateTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("No charges left"), FDASpentArtRules::IsSpent(EDASpentTest::AtMostZero, TEXT("0"), true, 0.0, FString()));
	TestFalse(TEXT("Charges left"), FDASpentArtRules::IsSpent(EDASpentTest::AtMostZero, TEXT("3"), true, 3.0, FString()));
	TestTrue(TEXT("Below zero counts"), FDASpentArtRules::IsSpent(EDASpentTest::AtMostZero, TEXT("-1"), true, -1.0, FString()));
	TestTrue(TEXT("Number given only as text"), FDASpentArtRules::IsSpent(EDASpentTest::AtMostZero, TEXT(" 0 "), false, 0.0, FString()));
	TestFalse(TEXT("Not a number"), FDASpentArtRules::IsSpent(EDASpentTest::AtMostZero, TEXT("Closed"), false, 0.0, FString()));

	TestTrue(TEXT("Open chest"), FDASpentArtRules::IsSpent(EDASpentTest::TextMatches, TEXT("Open"), false, 0.0, TEXT("Open|Empty")));
	TestTrue(TEXT("Empty chest, case ignored"), FDASpentArtRules::IsSpent(EDASpentTest::TextMatches, TEXT("empty"), false, 0.0, TEXT("Open|Empty")));
	TestTrue(TEXT("Qualified enum name"), FDASpentArtRules::IsSpent(EDASpentTest::TextMatches, TEXT("EDATreasureState::Empty"), false, 0.0, TEXT("Open | Empty")));
	TestFalse(TEXT("Closed chest"), FDASpentArtRules::IsSpent(EDASpentTest::TextMatches, TEXT("Closed"), false, 0.0, TEXT("Open|Empty")));
	TestFalse(TEXT("Whole words only: Opened is not Open"), FDASpentArtRules::IsSpent(EDASpentTest::TextMatches, TEXT("Opened"), false, 0.0, TEXT("Open")));
	TestFalse(TEXT("Empty SpentValue never matches"), FDASpentArtRules::IsSpent(EDASpentTest::TextMatches, TEXT("Empty"), false, 0.0, FString()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASpentArtPlacementTest, "DA.Gameplay.Art.Spent.Placement", DASpentArtTests::TestFlags)
bool FDASpentArtPlacementTest::RunTest(const FString& Parameters)
{
	FDASpentArt Row;
	Row.Slot = TEXT("SpentTree");
	Row.Fit = EDAPlaceholderFit::Footprint;
	Row.Scale = FVector(0.5);
	Row.Rotation = FRotator(0.0, 90.0, 0.0);
	Row.Offset = FVector(1.0, 2.0, 3.0);
	Row.bStandOnFloor = false;
	const FDAPlaceholderArt Placement = FDASpentArtRules::AsPlacement(Row);
	TestEqual(TEXT("Slot"), Placement.Slot, Row.Slot);
	TestTrue(TEXT("Fit"), Placement.Fit == EDAPlaceholderFit::Footprint);
	TestEqual(TEXT("Scale"), Placement.Scale, Row.Scale);
	TestEqual(TEXT("Rotation"), Placement.Rotation, Row.Rotation);
	TestEqual(TEXT("Offset"), Placement.Offset, Row.Offset);
	TestFalse(TEXT("Stand on floor"), Placement.bStandOnFloor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASpentArtDefaultsTest, "DA.Gameplay.Art.Spent.Defaults", DASpentArtTests::TestFlags)
bool FDASpentArtDefaultsTest::RunTest(const FString& Parameters)
{
	const TArray<FDASpentArt> Defaults = UDASpentArtSettings::MakeDefaultRows();
	for (const TCHAR* Kind : { TEXT("Tree"), TEXT("Rock"), TEXT("IronVein"), TEXT("HerbPatch"), TEXT("SaltDeposit") })
	{
		TestTrue(FString::Printf(TEXT("A spent look for %s"), Kind), Defaults.ContainsByPredicate([Kind](const FDASpentArt& Row) { return Row.MatchValue == Kind; }));
	}
	for (const FDASpentArt& Row : Defaults)
	{
		const FString Mesh = Row.Mesh.ToSoftObjectPath().ToString();
		TestTrue(FString::Printf(TEXT("%s uses a made mesh"), *Row.Slot.ToString()), Mesh.StartsWith(TEXT("/Game/DarkAge/Art/Meshes/SM_DA_")));
		TestFalse(FString::Printf(TEXT("%s watches a state"), *Row.Slot.ToString()), Row.StateProperty.IsNone());

		// The rows name gameplay code by string; check every name still exists so a rename fails here.
		const UClass* Class = Row.ActorClass.LoadSynchronous();
		if (!TestNotNull(FString::Printf(TEXT("%s class loads"), *Row.Slot.ToString()), Class))
		{
			continue;
		}
		TestNotNull(FString::Printf(TEXT("%s has %s"), *Row.Slot.ToString(), *Row.StateProperty.ToString()), FindFProperty<FProperty>(Class, Row.StateProperty));
		if (!Row.MatchProperty.IsNone())
		{
			TestNotNull(FString::Printf(TEXT("%s has %s"), *Row.Slot.ToString(), *Row.MatchProperty.ToString()), FindFProperty<FProperty>(Class, Row.MatchProperty));
		}
		if (!Row.BlueprintEvent.IsNone())
		{
			TestNotNull(FString::Printf(TEXT("%s has event %s"), *Row.Slot.ToString(), *Row.BlueprintEvent.ToString()), Class->FindFunctionByName(Row.BlueprintEvent));
		}
	}

	// Living stations match on the station tag by name too.
	for (const FDAStationLife& Life : UDAStationLifeSettings::MakeDefaultStations())
	{
		const UClass* Class = Life.ActorClass.LoadSynchronous();
		if (TestNotNull(FString::Printf(TEXT("%s class loads"), *Life.Slot.ToString()), Class))
		{
			TestNotNull(FString::Printf(TEXT("%s has %s"), *Life.Slot.ToString(), *Life.MatchProperty.ToString()), FindFProperty<FProperty>(Class, Life.MatchProperty));
		}
	}
	return true;
}

#endif
