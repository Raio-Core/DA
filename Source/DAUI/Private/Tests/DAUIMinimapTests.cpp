// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the minimap's maths: placing, dragging, resizing, zooming, turning and which dots to draw.
// No world or widget is needed.
// Run: Window > Test Automation, filter "DA.UI.Minimap", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.UI.Minimap;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIMinimapLogic.h"

#include <limits>

namespace DAUIMinimapTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	const FVector2D Hud(1920.0, 1080.0);
	constexpr double Tol = 1.e-3;

	FDAMinimapLayout Make(EDAMinimapCorner Corner, double X, double Y, float Size)
	{
		FDAMinimapLayout Layout;
		Layout.Corner = Corner;
		Layout.Offset = FVector2D(X, Y);
		Layout.Size = Size;
		return Layout;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapTopLeftTest, "DA.UI.Minimap.TopLeft", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapTopLeftTest::RunTest(const FString& Parameters)
{
	using namespace DAUIMinimapTests;
	FVector2D P = DAUIMinimapLogic::TopLeft(Make(EDAMinimapCorner::TopLeft, 10.0, 20.0, 200.f), Hud);
	TestEqual(TEXT("top-left x"), P.X, 10.0);
	TestEqual(TEXT("top-left y"), P.Y, 20.0);

	P = DAUIMinimapLogic::TopLeft(Make(EDAMinimapCorner::TopRight, 10.0, 20.0, 200.f), Hud);
	TestEqual(TEXT("top-right x is measured from the right edge"), P.X, 1920.0 - 10.0 - 200.0);
	TestEqual(TEXT("top-right y"), P.Y, 20.0);

	P = DAUIMinimapLogic::TopLeft(Make(EDAMinimapCorner::BottomLeft, 10.0, 20.0, 200.f), Hud);
	TestEqual(TEXT("bottom-left y is measured from the bottom"), P.Y, 1080.0 - 20.0 - 200.0);

	P = DAUIMinimapLogic::TopLeft(Make(EDAMinimapCorner::BottomRight, 0.0, 0.0, 200.f), Hud);
	TestEqual(TEXT("bottom-right flush x"), P.X, 1720.0);
	TestEqual(TEXT("bottom-right flush y"), P.Y, 880.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapClampTest, "DA.UI.Minimap.Clamp", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapClampTest::RunTest(const FString& Parameters)
{
	using namespace DAUIMinimapTests;
	FDAMinimapLayout L = DAUIMinimapLogic::Clamp(Make(EDAMinimapCorner::TopRight, 24.0, 24.0, 2000.f), Hud, 140.f, 560.f);
	TestEqual(TEXT("size capped at max"), L.Size, 560.f);

	L = DAUIMinimapLogic::Clamp(Make(EDAMinimapCorner::TopRight, 24.0, 24.0, 10.f), Hud, 140.f, 560.f);
	TestEqual(TEXT("size raised to min"), L.Size, 140.f);

	L = DAUIMinimapLogic::Clamp(Make(EDAMinimapCorner::TopLeft, -50.0, 5000.0, 200.f), Hud, 140.f, 560.f);
	TestEqual(TEXT("negative offset becomes 0"), L.Offset.X, 0.0);
	TestEqual(TEXT("offset keeps the box on screen"), L.Offset.Y, 1080.0 - 200.0);
	TestTrue(TEXT("corner kept"), L.Corner == EDAMinimapCorner::TopLeft);

	L = DAUIMinimapLogic::Clamp(Make(EDAMinimapCorner::TopLeft, 0.0, 0.0, 400.f), FVector2D(300.0, 250.0), 140.f, 560.f);
	TestEqual(TEXT("a tiny window shrinks the box to fit"), L.Size, 250.f);

	L = DAUIMinimapLogic::Clamp(Make(EDAMinimapCorner::TopLeft, 900.0, 900.0, 300.f), FVector2D::ZeroVector, 140.f, 560.f);
	TestEqual(TEXT("no HUD size yet keeps offsets"), L.Offset.X, 900.0);
	TestEqual(TEXT("no HUD size yet still clamps size"), L.Size, 300.f);

	L = DAUIMinimapLogic::Clamp(Make(EDAMinimapCorner::TopLeft, 0.0, 0.0, std::numeric_limits<float>::quiet_NaN()), Hud, 140.f, 560.f);
	TestEqual(TEXT("a broken saved size falls back to the minimum"), L.Size, 140.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapDragTest, "DA.UI.Minimap.DragSnapsToNearestCorner", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapDragTest::RunTest(const FString& Parameters)
{
	using namespace DAUIMinimapTests;
	FDAMinimapLayout L = DAUIMinimapLogic::FromTopLeft(FVector2D(100.0, 50.0), 200.f, Hud, 140.f, 560.f);
	TestTrue(TEXT("upper left quarter -> top-left"), L.Corner == EDAMinimapCorner::TopLeft);
	TestEqual(TEXT("offset x from left"), L.Offset.X, 100.0);
	TestEqual(TEXT("offset y from top"), L.Offset.Y, 50.0);

	L = DAUIMinimapLogic::FromTopLeft(FVector2D(1600.0, 800.0), 200.f, Hud, 140.f, 560.f);
	TestTrue(TEXT("lower right quarter -> bottom-right"), L.Corner == EDAMinimapCorner::BottomRight);
	TestEqual(TEXT("offset x from right"), L.Offset.X, 1920.0 - 1600.0 - 200.0);
	TestEqual(TEXT("offset y from bottom"), L.Offset.Y, 1080.0 - 800.0 - 200.0);

	L = DAUIMinimapLogic::FromTopLeft(FVector2D(1700.0, 10.0), 200.f, Hud, 140.f, 560.f);
	TestTrue(TEXT("upper right -> top-right"), L.Corner == EDAMinimapCorner::TopRight);

	L = DAUIMinimapLogic::FromTopLeft(FVector2D(10.0, 900.0), 200.f, Hud, 140.f, 560.f);
	TestTrue(TEXT("lower left -> bottom-left"), L.Corner == EDAMinimapCorner::BottomLeft);

	// Dragged past the edge: stays flush, never off screen.
	L = DAUIMinimapLogic::FromTopLeft(FVector2D(2500.0, -300.0), 200.f, Hud, 140.f, 560.f);
	TestTrue(TEXT("off the top right -> top-right"), L.Corner == EDAMinimapCorner::TopRight);
	TestEqual(TEXT("flush right"), L.Offset.X, 0.0);
	TestEqual(TEXT("flush top"), L.Offset.Y, 0.0);

	// Round trip: the layout puts the box back where it was dropped.
	const FVector2D Dropped(1234.0, 567.0);
	L = DAUIMinimapLogic::FromTopLeft(Dropped, 220.f, Hud, 140.f, 560.f);
	const FVector2D Back = DAUIMinimapLogic::TopLeft(L, Hud);
	TestEqual(TEXT("round trip x"), Back.X, Dropped.X, Tol);
	TestEqual(TEXT("round trip y"), Back.Y, Dropped.Y, Tol);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapResizeTest, "DA.UI.Minimap.Resize", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapResizeTest::RunTest(const FString& Parameters)
{
	using namespace DAUIMinimapTests;
	// Anchored top-right: the grip is bottom-left, so dragging down and left grows it.
	TestEqual(TEXT("top-right grows down-left"), DAUIMinimapLogic::ResizeFromDrag(200.f, EDAMinimapCorner::TopRight, FVector2D(-40.0, 40.0)), 240.f);
	TestEqual(TEXT("top-right shrinks up-right"), DAUIMinimapLogic::ResizeFromDrag(200.f, EDAMinimapCorner::TopRight, FVector2D(20.0, -20.0)), 180.f);
	// Anchored top-left: the grip is bottom-right.
	TestEqual(TEXT("top-left grows down-right"), DAUIMinimapLogic::ResizeFromDrag(200.f, EDAMinimapCorner::TopLeft, FVector2D(30.0, 30.0)), 230.f);
	// Anchored bottom-right: the grip is top-left.
	TestEqual(TEXT("bottom-right grows up-left"), DAUIMinimapLogic::ResizeFromDrag(200.f, EDAMinimapCorner::BottomRight, FVector2D(-10.0, -30.0)), 220.f);
	// Moving along the edge only half counts, which keeps it square.
	TestEqual(TEXT("one axis counts half"), DAUIMinimapLogic::ResizeFromDrag(200.f, EDAMinimapCorner::BottomLeft, FVector2D(40.0, 0.0)), 220.f);

	// The anchored corner does not move when the size changes.
	FDAMinimapLayout L = Make(EDAMinimapCorner::TopRight, 24.0, 24.0, 200.f);
	const double RightBefore = DAUIMinimapLogic::TopLeft(L, Hud).X + L.Size;
	L.Size = 300.f;
	const double RightAfter = DAUIMinimapLogic::TopLeft(L, Hud).X + L.Size;
	TestEqual(TEXT("right edge stays put"), RightAfter, RightBefore, Tol);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapProjectionTest, "DA.UI.Minimap.WorldToMinimap", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapProjectionTest::RunTest(const FString& Parameters)
{
	using namespace DAUIMinimapTests;
	const FVector2D Centre(1000.0, 2000.0);
	bool bInside = false;

	FVector2D P = DAUIMinimapLogic::WorldToMinimap(Centre, Centre, 5000.f, 200.f, 0.f, bInside);
	TestTrue(TEXT("player is inside"), bInside);
	TestEqual(TEXT("player at middle x"), P.X, 100.0, Tol);
	TestEqual(TEXT("player at middle y"), P.Y, 100.0, Tol);

	// North up: +X (north) is up the screen, +Y (east) is right.
	P = DAUIMinimapLogic::WorldToMinimap(Centre + FVector2D(5000.0, 0.0), Centre, 5000.f, 200.f, 0.f, bInside);
	TestTrue(TEXT("edge counts as inside"), bInside);
	TestEqual(TEXT("north is the top edge"), P.Y, 0.0, Tol);
	TestEqual(TEXT("north is centred"), P.X, 100.0, Tol);
	P = DAUIMinimapLogic::WorldToMinimap(Centre + FVector2D(0.0, 2500.0), Centre, 5000.f, 200.f, 0.f, bInside);
	TestEqual(TEXT("east is right"), P.X, 150.0, Tol);
	TestEqual(TEXT("east is level"), P.Y, 100.0, Tol);

	P = DAUIMinimapLogic::WorldToMinimap(Centre + FVector2D(0.0, 6000.0), Centre, 5000.f, 200.f, 0.f, bInside);
	TestFalse(TEXT("beyond the radius is outside"), bInside);

	// Facing east with the map turning: east is now up and north is to the left.
	P = DAUIMinimapLogic::WorldToMinimap(Centre + FVector2D(0.0, 2500.0), Centre, 5000.f, 200.f, 90.f, bInside);
	TestEqual(TEXT("turned: east is up"), P.Y, 50.0, Tol);
	TestEqual(TEXT("turned: east is centred"), P.X, 100.0, Tol);
	P = DAUIMinimapLogic::WorldToMinimap(Centre + FVector2D(2500.0, 0.0), Centre, 5000.f, 200.f, 90.f, bInside);
	TestEqual(TEXT("turned: north is left"), P.X, 50.0, Tol);

	// A diagonal point is inside the square's corner but beyond the radius.
	P = DAUIMinimapLogic::WorldToMinimap(Centre + FVector2D(4500.0, 4500.0), Centre, 5000.f, 200.f, 0.f, bInside);
	TestTrue(TEXT("square corners count"), bInside);

	P = DAUIMinimapLogic::WorldToMinimap(Centre, Centre, 0.f, 200.f, 0.f, bInside);
	TestFalse(TEXT("zero radius draws nothing"), bInside);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapArrowTest, "DA.UI.Minimap.ArrowAndNorth", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapArrowTest::RunTest(const FString& Parameters)
{
	using namespace DAUIMinimapTests;
	TestEqual(TEXT("north up, facing east: arrow points right"), DAUIMinimapLogic::ArrowAngle(90.f, 0.f), 90.f, 1.e-3f);
	TestEqual(TEXT("turning map, facing where the camera looks: arrow points up"), DAUIMinimapLogic::ArrowAngle(135.f, 135.f), 0.f, 1.e-3f);
	TestEqual(TEXT("wraps below zero"), DAUIMinimapLogic::ArrowAngle(10.f, 30.f), 340.f, 1.e-3f);

	FVector2D N = DAUIMinimapLogic::NorthMarker(200.f, 0.f, 10.f);
	TestEqual(TEXT("north up: N at top centre x"), N.X, 100.0, Tol);
	TestEqual(TEXT("north up: N at top centre y"), N.Y, 10.0, Tol);
	N = DAUIMinimapLogic::NorthMarker(200.f, 90.f, 10.f);
	TestEqual(TEXT("facing east: N on the left x"), N.X, 10.0, Tol);
	TestEqual(TEXT("facing east: N on the left y"), N.Y, 100.0, Tol);
	N = DAUIMinimapLogic::NorthMarker(200.f, 315.f, 10.f);
	TestEqual(TEXT("facing north-west: N in the top-right corner x"), N.X, 190.0, Tol);
	TestEqual(TEXT("facing north-west: N in the top-right corner y"), N.Y, 10.0, Tol);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapZoomTest, "DA.UI.Minimap.Zoom", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapZoomTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("one step in"), DAUIMinimapLogic::ZoomRadius(5000.f, 1, 1500.f, 30000.f), 4000.f, 1.e-2f);
	TestEqual(TEXT("one step out undoes it"), DAUIMinimapLogic::ZoomRadius(4000.f, -1, 1500.f, 30000.f), 5000.f, 1.e-2f);
	TestEqual(TEXT("stops at the closest"), DAUIMinimapLogic::ZoomRadius(2000.f, 10, 1500.f, 30000.f), 1500.f);
	TestEqual(TEXT("stops at the furthest"), DAUIMinimapLogic::ZoomRadius(20000.f, -10, 1500.f, 30000.f), 30000.f);
	TestEqual(TEXT("no steps clamps a saved value"), DAUIMinimapLogic::ZoomRadius(99999.f, 0, 1500.f, 30000.f), 30000.f);
	TestEqual(TEXT("a broken value starts mid-range"), DAUIMinimapLogic::ZoomRadius(-5.f, 0, 1000.f, 3000.f), 2000.f);
	TestEqual(TEXT("swapped limits do not invert"), DAUIMinimapLogic::ZoomRadius(500.f, 0, 2000.f, 1000.f), 2000.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapUVTest, "DA.UI.Minimap.TextureCrop", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapUVTest::RunTest(const FString& Parameters)
{
	using namespace DAUIMinimapTests;
	const FVector2D Min(-10000.0, -10000.0);
	const FVector2D Max(10000.0, 10000.0);
	FVector2D UVMin, UVMax;

	DAUIMinimapLogic::TextureUVRegion(FVector2D(0.0, 0.0), 2000.f, Min, Max, 1.f, UVMin, UVMax);
	TestEqual(TEXT("centre crop u min"), UVMin.X, 0.4, Tol);
	TestEqual(TEXT("centre crop u max"), UVMax.X, 0.6, Tol);
	TestEqual(TEXT("centre crop v min"), UVMin.Y, 0.4, Tol);
	TestEqual(TEXT("centre crop v max"), UVMax.Y, 0.6, Tol);

	// Far north-east: top-right of the picture (u high, v low).
	DAUIMinimapLogic::TextureUVRegion(FVector2D(8000.0, 8000.0), 1000.f, Min, Max, 1.f, UVMin, UVMax);
	TestEqual(TEXT("north-east u centre"), (UVMin.X + UVMax.X) * 0.5, 0.9, Tol);
	TestEqual(TEXT("north-east v centre"), (UVMin.Y + UVMax.Y) * 0.5, 0.1, Tol);

	DAUIMinimapLogic::TextureUVRegion(FVector2D(0.0, 0.0), 2000.f, Min, Max, 2.f, UVMin, UVMax);
	TestEqual(TEXT("extent scale widens the crop"), UVMax.X - UVMin.X, 0.4, Tol);

	DAUIMinimapLogic::TextureUVRegion(FVector2D(0.0, 0.0), 2000.f, Min, Min, 1.f, UVMin, UVMax);
	TestEqual(TEXT("a map with no extent shows the whole picture"), UVMin.X, 0.0, Tol);
	TestEqual(TEXT("a map with no extent shows the whole picture (max)"), UVMax.Y, 1.0, Tol);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapMarkerTest, "DA.UI.Minimap.Markers", DAUIMinimapTests::TestFlags)
bool FDAUIMinimapMarkerTest::RunTest(const FString& Parameters)
{
	using DAUIMinimapLogic::FMarkerFacts;
	using DAUIMinimapLogic::ResolveMarker;

	FMarkerFacts Player;
	Player.bPlayerControlled = true;
	TestTrue(TEXT("other players hidden by default"), ResolveMarker(Player, false) == EDAMinimapMarker::None);
	TestTrue(TEXT("other players shown when allowed"), ResolveMarker(Player, true) == EDAMinimapMarker::OtherPlayer);

	FMarkerFacts Bandit;
	Bandit.bEnemy = true;
	TestTrue(TEXT("enemy is hostile"), ResolveMarker(Bandit, false) == EDAMinimapMarker::Hostile);

	FMarkerFacts Deer;
	Deer.bEnemy = true;
	Deer.bAnimal = true;
	TestTrue(TEXT("skittish or defensive animal is an animal"), ResolveMarker(Deer, false) == EDAMinimapMarker::Animal);
	Deer.bAggressiveAnimal = true;
	TestTrue(TEXT("a wolf is hostile"), ResolveMarker(Deer, false) == EDAMinimapMarker::Hostile);

	FMarkerFacts Villager;
	Villager.bNpc = true;
	TestTrue(TEXT("simulated NPC"), ResolveMarker(Villager, false) == EDAMinimapMarker::Npc);
	Villager.bDead = true;
	TestTrue(TEXT("dead NPC gets no dot"), ResolveMarker(Villager, false) == EDAMinimapMarker::None);

	FMarkerFacts Hidden = Bandit;
	Hidden.bTaggedHidden = true;
	TestTrue(TEXT("Minimap.Hidden tag wins"), ResolveMarker(Hidden, true) == EDAMinimapMarker::None);

	FMarkerFacts Unknown;
	TestTrue(TEXT("unknown pawns get no dot"), ResolveMarker(Unknown, true) == EDAMinimapMarker::None);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
