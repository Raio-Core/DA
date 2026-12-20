// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the minimap's live ground view sizing and the calm-animal rule. No world is needed.
// Run: Window > Test Automation, filter "DA.UI.Minimap", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.UI.Minimap;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIMinimapExtraLogic.h"

#include <limits>

namespace DAUIMinimapExtraTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapGroundSizeTest, "DA.UI.Minimap.GroundViewSize", DAUIMinimapExtraTests::TestFlags)
bool FDAUIMinimapGroundSizeTest::RunTest(const FString& Parameters)
{
	int32 W = 0;
	int32 H = 0;
	DAUIMinimapLogic::GroundTargetSize(512, 1.0, W, H);
	TestEqual(TEXT("square width"), W, 512);
	TestEqual(TEXT("square height"), H, 512);

	DAUIMinimapLogic::GroundTargetSize(512, 2.0, W, H);
	TestEqual(TEXT("wide: long side across"), W, 512);
	TestEqual(TEXT("wide: half as tall"), H, 256);

	DAUIMinimapLogic::GroundTargetSize(512, 0.5, W, H);
	TestEqual(TEXT("tall: long side down"), H, 512);
	TestEqual(TEXT("tall: half as wide"), W, 256);

	DAUIMinimapLogic::GroundTargetSize(512, 1000.0, W, H);
	TestEqual(TEXT("a sliver keeps 16 pixels"), H, 16);

	DAUIMinimapLogic::GroundTargetSize(9000, 1.0, W, H);
	TestEqual(TEXT("resolution capped"), W, 2048);
	DAUIMinimapLogic::GroundTargetSize(512, std::numeric_limits<double>::quiet_NaN(), W, H);
	TestEqual(TEXT("bad aspect is square"), H, 512);

	TestEqual(TEXT("width in cm from size and zoom"), DAUIMinimapLogic::GroundViewWidthCm(200.0, 0.01), 20000.0, 1.e-6);
	TestEqual(TEXT("no zoom yet falls back to 1 m"), DAUIMinimapLogic::GroundViewWidthCm(200.0, 0.0), 100.0, 1.e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIMinimapCalmAnimalTest, "DA.UI.Minimap.CalmAnimals", DAUIMinimapExtraTests::TestFlags)
bool FDAUIMinimapCalmAnimalTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("skittish deer is calm"), DAUIMinimapLogic::IsCalmAnimal(true, TEXT("Skittish")));
	TestTrue(TEXT("defensive boar is calm"), DAUIMinimapLogic::IsCalmAnimal(true, TEXT("Defensive")));
	TestFalse(TEXT("wolf is not"), DAUIMinimapLogic::IsCalmAnimal(true, TEXT("Aggressive")));
	TestFalse(TEXT("full enum name for a wolf is not"), DAUIMinimapLogic::IsCalmAnimal(true, TEXT("EDAAnimalTemperament::Aggressive")));
	TestFalse(TEXT("bandits and monsters are not animals"), DAUIMinimapLogic::IsCalmAnimal(false, TEXT("Skittish")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
