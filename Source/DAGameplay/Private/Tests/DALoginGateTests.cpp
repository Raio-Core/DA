// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit test for holding a listen-server host's load until every system has registered what it saves.
// Run: "Automation RunTests DA.Gameplay.Persistence.Host"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Persistence/DALoginGate.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPersistenceHostWaitsTest, "DA.Gameplay.Persistence.Host.WaitsForWorld",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDAPersistenceHostWaitsTest::RunTest(const FString& Parameters)
{
	TDALoginGate<int32> Gate;
	TestTrue(TEXT("The host waits before the world begins play"), Gate.Hold(7));
	TestTrue(TEXT("So does a second early login"), Gate.Hold(3));
	TestTrue(TEXT("And one who then leaves"), Gate.Hold(5));
	TestTrue(TEXT("A repeated login still waits"), Gate.Hold(7));
	TestTrue(TEXT("Leaving while waiting is noticed"), Gate.Forget(5));
	TestFalse(TEXT("Leaving twice is not"), Gate.Forget(5));

	const TArray<int32> Ready = Gate.Open();
	TestTrue(TEXT("Those still here load once each, in login order"), Ready == TArray<int32>({ 7, 3 }));

	TestFalse(TEXT("Later logins load at once"), Gate.Hold(9));
	TestTrue(TEXT("Nobody is loaded twice"), Gate.Open().IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
