// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the map and compass maths. No world is needed.
// Run: Window > Test Automation, filter "DA.UI.Map", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.UI.Map;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIMapLogic.h"

namespace DAUIMapTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	const FVector2D Min(-1000.0, -1000.0);
	const FVector2D Max(1000.0, 1000.0);
	const FVector2D Size(500.0, 400.0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMapWorldToMapTest, "DA.UI.Map.WorldToMap", DAUIMapTests::TestFlags)
bool FDAUIMapWorldToMapTest::RunTest(const FString& Parameters)
{
	bool bInside = false;
	FVector2D P = DAUIMapLogic::WorldToMap(FVector2D(0.0, 0.0), DAUIMapTests::Min, DAUIMapTests::Max, DAUIMapTests::Size, bInside);
	TestTrue(TEXT("centre is inside"), bInside);
	TestEqual(TEXT("centre x"), P.X, 250.0);
	TestEqual(TEXT("centre y"), P.Y, 200.0);

	// North (+X) is up: the top of the picture is pixel y 0. East (+Y) is right.
	P = DAUIMapLogic::WorldToMap(FVector2D(1000.0, 1000.0), DAUIMapTests::Min, DAUIMapTests::Max, DAUIMapTests::Size, bInside);
	TestTrue(TEXT("north-east corner is inside"), bInside);
	TestEqual(TEXT("north-east x is the right edge"), P.X, 500.0);
	TestEqual(TEXT("north-east y is the top"), P.Y, 0.0);

	P = DAUIMapLogic::WorldToMap(FVector2D(-1000.0, -1000.0), DAUIMapTests::Min, DAUIMapTests::Max, DAUIMapTests::Size, bInside);
	TestEqual(TEXT("south-west x is the left edge"), P.X, 0.0);
	TestEqual(TEXT("south-west y is the bottom"), P.Y, 400.0);

	P = DAUIMapLogic::WorldToMap(FVector2D(5000.0, -9000.0), DAUIMapTests::Min, DAUIMapTests::Max, DAUIMapTests::Size, bInside);
	TestFalse(TEXT("outside is flagged"), bInside);
	TestEqual(TEXT("outside clamps x"), P.X, 0.0);
	TestEqual(TEXT("outside clamps y"), P.Y, 0.0);

	P = DAUIMapLogic::WorldToMap(FVector2D(7.0, 7.0), FVector2D(10.0, 10.0), FVector2D(10.0, 10.0), DAUIMapTests::Size, bInside);
	TestEqual(TEXT("empty map centres x"), P.X, 250.0);
	TestEqual(TEXT("empty map centres y"), P.Y, 200.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMapHeadingTest, "DA.UI.Map.Heading", DAUIMapTests::TestFlags)
bool FDAUIMapHeadingTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("yaw 0 is north"), FString(DAUIMapLogic::HeadingLabel(0.f)), FString(TEXT("N")));
	TestEqual(TEXT("yaw 90 is east"), FString(DAUIMapLogic::HeadingLabel(90.f)), FString(TEXT("E")));
	TestEqual(TEXT("yaw -90 is west"), FString(DAUIMapLogic::HeadingLabel(-90.f)), FString(TEXT("W")));
	TestEqual(TEXT("yaw 180 is south"), FString(DAUIMapLogic::HeadingLabel(180.f)), FString(TEXT("S")));
	TestEqual(TEXT("yaw 44 rounds to north-east"), FString(DAUIMapLogic::HeadingLabel(44.f)), FString(TEXT("NE")));
	TestEqual(TEXT("yaw 359 wraps to north"), FString(DAUIMapLogic::HeadingLabel(359.f)), FString(TEXT("N")));
	TestEqual(TEXT("negative yaw wraps"), DAUIMapLogic::HeadingDegrees(-90.f), 270.f);
	TestEqual(TEXT("big yaw wraps"), DAUIMapLogic::HeadingDegrees(450.f), 90.f);
	TestEqual(TEXT("NaN is north"), DAUIMapLogic::HeadingDegrees(NAN), 0.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
