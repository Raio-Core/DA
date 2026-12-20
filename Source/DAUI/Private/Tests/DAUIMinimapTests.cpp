// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the minimap maths. No world is needed.
// Run: Window > Test Automation, filter "DA.UI.Minimap", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.UI.Minimap;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIMinimapLogic.h"

namespace DAUIMinimapTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr double Tolerance = 0.01;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapWorldToLocalTest, "DA.UI.Minimap.WorldToLocal", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapWorldToLocalTest::RunTest(const FString& Parameters)
{
	const FVector2D Centre(1000.0, 2000.0);
	// North-up: 100 cm north of the player is straight up (negative y), 100 cm east is right.
	FVector2D P = DAUIMinimapLogic::WorldToLocal(Centre + FVector2D(100.0, 0.0), Centre, 0.5, 0.0);
	TestEqual(TEXT("north is up x"), P.X, 0.0, DAUIMinimapTests::Tolerance);
	TestEqual(TEXT("north is up y"), P.Y, -50.0, DAUIMinimapTests::Tolerance);
	P = DAUIMinimapLogic::WorldToLocal(Centre + FVector2D(0.0, 100.0), Centre, 0.5, 0.0);
	TestEqual(TEXT("east is right x"), P.X, 50.0, DAUIMinimapTests::Tolerance);
	TestEqual(TEXT("east is right y"), P.Y, 0.0, DAUIMinimapTests::Tolerance);

	// Facing east with a turning map: what is east of you is up, what is north is on the left.
	P = DAUIMinimapLogic::WorldToLocal(Centre + FVector2D(0.0, 100.0), Centre, 1.0, 90.0);
	TestEqual(TEXT("turned: east is up x"), P.X, 0.0, DAUIMinimapTests::Tolerance);
	TestEqual(TEXT("turned: east is up y"), P.Y, -100.0, DAUIMinimapTests::Tolerance);
	P = DAUIMinimapLogic::WorldToLocal(Centre + FVector2D(100.0, 0.0), Centre, 1.0, 90.0);
	TestEqual(TEXT("turned: north is left x"), P.X, -100.0, DAUIMinimapTests::Tolerance);
	TestEqual(TEXT("turned: north is left y"), P.Y, 0.0, DAUIMinimapTests::Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapEdgeTest, "DA.UI.Minimap.InsideAndEdge", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapEdgeTest::RunTest(const FString& Parameters)
{
	const FVector2D Half(100.0, 100.0);
	TestTrue(TEXT("square corner is inside"), DAUIMinimapLogic::IsInside(FVector2D(95.0, 95.0), Half, EDAMinimapShape::Square));
	TestFalse(TEXT("circle corner is outside"), DAUIMinimapLogic::IsInside(FVector2D(95.0, 95.0), Half, EDAMinimapShape::Circle));

	FVector2D P = DAUIMinimapLogic::PinToEdge(FVector2D(500.0, 0.0), Half, EDAMinimapShape::Square, 10.0);
	TestEqual(TEXT("square pin x"), P.X, 90.0, DAUIMinimapTests::Tolerance);
	TestEqual(TEXT("square pin y"), P.Y, 0.0, DAUIMinimapTests::Tolerance);
	P = DAUIMinimapLogic::PinToEdge(FVector2D(300.0, 300.0), Half, EDAMinimapShape::Circle, 0.0);
	TestEqual(TEXT("circle pin length"), P.Size(), 100.0, DAUIMinimapTests::Tolerance);
	P = DAUIMinimapLogic::PinToEdge(FVector2D(20.0, 30.0), Half, EDAMinimapShape::Circle, 0.0);
	TestTrue(TEXT("inside points stay"), (P).Equals(FVector2D(20.0, 30.0), 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapClipTest, "DA.UI.Minimap.ClipSegment", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapClipTest::RunTest(const FString& Parameters)
{
	const FVector2D Half(100.0, 100.0);
	FVector2D A;
	FVector2D B;
	TestTrue(TEXT("crossing road is kept (square)"), DAUIMinimapLogic::ClipSegment(FVector2D(-500.0, 0.0), FVector2D(500.0, 0.0), Half, EDAMinimapShape::Square, A, B));
	TestEqual(TEXT("cut at left edge"), A.X, -100.0, DAUIMinimapTests::Tolerance);
	TestEqual(TEXT("cut at right edge"), B.X, 100.0, DAUIMinimapTests::Tolerance);

	TestTrue(TEXT("crossing road is kept (circle)"), DAUIMinimapLogic::ClipSegment(FVector2D(0.0, -500.0), FVector2D(0.0, 500.0), Half, EDAMinimapShape::Circle, A, B));
	TestEqual(TEXT("cut at circle top"), A.Y, -100.0, DAUIMinimapTests::Tolerance);
	TestEqual(TEXT("cut at circle bottom"), B.Y, 100.0, DAUIMinimapTests::Tolerance);

	TestFalse(TEXT("road off the map is dropped"), DAUIMinimapLogic::ClipSegment(FVector2D(200.0, 200.0), FVector2D(300.0, 250.0), Half, EDAMinimapShape::Square, A, B));
	TestFalse(TEXT("road past the circle's corner is dropped"), DAUIMinimapLogic::ClipSegment(FVector2D(90.0, 200.0), FVector2D(200.0, 90.0), Half, EDAMinimapShape::Circle, A, B));

	TestTrue(TEXT("road wholly inside is unchanged"), DAUIMinimapLogic::ClipSegment(FVector2D(-10.0, 5.0), FVector2D(20.0, -5.0), Half, EDAMinimapShape::Circle, A, B));
	TestTrue(TEXT("inside start"), (A).Equals(FVector2D(-10.0, 5.0), 0.01));
	TestTrue(TEXT("inside end"), (B).Equals(FVector2D(20.0, -5.0), 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapZoomTest, "DA.UI.Minimap.Zoom", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapZoomTest::RunTest(const FString& Parameters)
{
	const TArray<float> Levels = { 40.f, 80.f, 150.f, 300.f };
	TestEqual(TEXT("zoom out one step"), DAUIMinimapLogic::StepZoom(150.f, Levels, 1), 300.f);
	TestEqual(TEXT("zoom in one step"), DAUIMinimapLogic::StepZoom(150.f, Levels, -1), 80.f);
	TestEqual(TEXT("snaps an odd value to the nearest level first"), DAUIMinimapLogic::StepZoom(160.f, Levels, 0), 150.f);
	TestEqual(TEXT("stops at the closest level"), DAUIMinimapLogic::StepZoom(40.f, Levels, -3), 40.f);
	TestEqual(TEXT("stops at the farthest level"), DAUIMinimapLogic::StepZoom(300.f, Levels, 5), 300.f);
	TestEqual(TEXT("no levels keeps the value"), DAUIMinimapLogic::StepZoom(123.f, TArray<float>(), 1), 123.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapLayoutTest, "DA.UI.Minimap.Layout", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapLayoutTest::RunTest(const FString& Parameters)
{
	const FVector2D Viewport(1920.0, 1080.0);
	const FVector2D Size(240.0, 240.0);

	FVector2D TopLeft = DAUIMinimapLogic::ResolveTopLeft(EDAMinimapCorner::TopRight, FVector2D(24.0, 24.0), Size, Viewport);
	TestEqual(TEXT("top right x"), TopLeft.X, 1920.0 - 24.0 - 240.0);
	TestEqual(TEXT("top right y"), TopLeft.Y, 24.0);
	TopLeft = DAUIMinimapLogic::ResolveTopLeft(EDAMinimapCorner::BottomLeft, FVector2D(10.0, 30.0), Size, Viewport);
	TestEqual(TEXT("bottom left x"), TopLeft.X, 10.0);
	TestEqual(TEXT("bottom left y"), TopLeft.Y, 1080.0 - 30.0 - 240.0);

	// An offset bigger than the screen still keeps the map on it.
	TopLeft = DAUIMinimapLogic::ResolveTopLeft(EDAMinimapCorner::TopLeft, FVector2D(5000.0, -50.0), Size, Viewport);
	TestEqual(TEXT("clamped x"), TopLeft.X, 1920.0 - 240.0);
	TestEqual(TEXT("clamped y"), TopLeft.Y, 0.0);

	// Dropping it near the bottom right hangs it from that corner, and resolving gives the same place back.
	EDAMinimapCorner Corner = EDAMinimapCorner::TopLeft;
	FVector2D Offset;
	DAUIMinimapLogic::SnapToCorner(FVector2D(1600.0, 800.0), Size, Viewport, Corner, Offset);
	TestTrue(TEXT("snaps to bottom right"), Corner == EDAMinimapCorner::BottomRight);
	TestEqual(TEXT("offset x"), Offset.X, 1920.0 - 1840.0);
	TestEqual(TEXT("offset y"), Offset.Y, 1080.0 - 1040.0);
	const FVector2D Back = DAUIMinimapLogic::ResolveTopLeft(Corner, Offset, Size, Viewport);
	TestTrue(TEXT("round trip"), (Back).Equals(FVector2D(1600.0, 800.0), 0.01));

	DAUIMinimapLogic::SnapToCorner(FVector2D(100.0, 100.0), Size, Viewport, Corner, Offset);
	TestTrue(TEXT("snaps to top left"), Corner == EDAMinimapCorner::TopLeft);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapSizeAndLabelTest, "DA.UI.Minimap.SizeAndLabel", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapSizeAndLabelTest::RunTest(const FString& Parameters)
{
	const FVector2D Min(120.0, 120.0);
	const FVector2D Max(560.0, 560.0);
	TestTrue(TEXT("square takes the larger side"), (DAUIMinimapLogic::ClampSize(FVector2D(200.0, 300.0), Min, Max, FVector2D(1920.0, 1080.0), true)).Equals(FVector2D(300.0, 300.0), 0.01));
	TestTrue(TEXT("not below min"), (DAUIMinimapLogic::ClampSize(FVector2D(10.0, 10.0), Min, Max, FVector2D(1920.0, 1080.0), true)).Equals(FVector2D(120.0, 120.0), 0.01));
	TestTrue(TEXT("not above max"), (DAUIMinimapLogic::ClampSize(FVector2D(900.0, 900.0), Min, Max, FVector2D(1920.0, 1080.0), true)).Equals(FVector2D(560.0, 560.0), 0.01));
	TestTrue(TEXT("fits a small screen"), (DAUIMinimapLogic::ClampSize(FVector2D(500.0, 500.0), Min, Max, FVector2D(800.0, 400.0), true)).Equals(FVector2D(360.0, 360.0), 0.01));
	TestTrue(TEXT("free aspect"), (DAUIMinimapLogic::ClampSize(FVector2D(400.0, 150.0), Min, Max, FVector2D(1920.0, 1080.0), false)).Equals(FVector2D(400.0, 150.0), 0.01));

	const TArray<FString> Prefixes = { TEXT("Region_"), TEXT("MarketRegion_") };
	TestEqual(TEXT("region prefix"), DAUIMinimapLogic::CleanLabel(TEXT("Region_city_01"), Prefixes), FString(TEXT("city 01")));
	TestEqual(TEXT("market prefix"), DAUIMinimapLogic::CleanLabel(TEXT("MarketRegion_Heartland"), Prefixes), FString(TEXT("Heartland")));
	TestEqual(TEXT("no prefix"), DAUIMinimapLogic::CleanLabel(TEXT("Ashford"), Prefixes), FString(TEXT("Ashford")));

	const TArray<FVector2D> Ring = DAUIMinimapLogic::CirclePoints(FVector2D(10.0, 0.0), 5.0, 8);
	TestEqual(TEXT("ring is closed"), Ring.Num(), 9);
	TestTrue(TEXT("ring starts and ends together"), Ring[0].Equals(Ring.Last(), 0.01));
	return true;
}

#endif
