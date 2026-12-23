// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "DACharacterMovementComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAMovementPolishDefaultsTest, "DA.Characters.Movement.PolishDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAMovementPolishDefaultsTest::RunTest(const FString& Parameters)
{
	const UDACharacterMovementComponent* Defaults = GetDefault<UDACharacterMovementComponent>();
	TestNotNull(TEXT("Movement CDO exists"), Defaults);
	TestTrue(TEXT("Crouch is enabled"), Defaults->NavAgentProps.bCanCrouch);
	TestTrue(TEXT("AirControl is tuned >= 0.3"), Defaults->AirControl >= 0.3f);
	TestTrue(TEXT("BrakingDecelerationWalking is crisp (>= 1800)"), Defaults->BrakingDecelerationWalking >= 1800.f);
	TestTrue(TEXT("SprintSpeedMultiplier > 1.4"), Defaults->SprintSpeedMultiplier > 1.4f);
	return true;
}

#endif
