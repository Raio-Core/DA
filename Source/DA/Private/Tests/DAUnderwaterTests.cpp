// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "DAUnderwaterSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUnderwaterSeaTest, "DA.Sky.Underwater.SeaIsBlue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAUnderwaterSeaTest::RunTest(const FString& Parameters)
{
	// Surface heights from Data/World/sundered_reach_water.json; the swimming volumes end 5 cm below them.
	TestTrue(TEXT("The Widow Sea"), UDAUnderwaterSubsystem::IsSea(-5.0));
	TestFalse(TEXT("The Grey Mere, the lowest lake"), UDAUnderwaterSubsystem::IsSea(145.0));
	TestFalse(TEXT("Heronstand"), UDAUnderwaterSubsystem::IsSea(295.0));
	return true;
}

#endif
