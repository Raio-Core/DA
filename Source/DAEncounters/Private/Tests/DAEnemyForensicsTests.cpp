// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// What a creature kill looks like to someone who inspects the body. Pure apart from transient definitions.
// Run: Window > Test Automation, filter "DA.Encounters.Forensics".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Enemies/DAEnemyDefinition.h"
#include "Forensics/DAEnemyForensicsSubsystem.h"
#include "Forensics/DAForensicsTypes.h"
#include "UObject/Package.h"

namespace DAEnemyForensicsTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEnemyForensicsTest, "DA.Encounters.Forensics.CreaturesLeaveTheirMark", DAEnemyForensicsTests::TestFlags)
bool FDAEnemyForensicsTest::RunTest(const FString& Parameters)
{
	UDAEnemyDefinition* Wolf = NewObject<UDAEnemyDefinition>(GetTransientPackage());
	Wolf->Animal.bIsAnimal = true;
	Wolf->bRootrotTouched = true;
	FDADeathRecord WolfKill;
	UDAEnemyForensicsSubsystem::DescribeEnemy(*Wolf, WolfKill);
	TestTrue(TEXT("Beast wounds and paw prints"), WolfKill.Wound == EDAForensicWound::Beast && WolfKill.TrackMaker == EDAForensicTrackMaker::Beast);
	TestTrue(TEXT("Rootrot marks the body"), WolfKill.bRootrotTouched);
	TestTrue(TEXT("Violence"), WolfKill.Cause == EDAForensicCause::Violence);

	UDAEnemyDefinition* Bandit = NewObject<UDAEnemyDefinition>(GetTransientPackage());
	Bandit->Faction = TEXT("Bandits");
	FDADeathRecord BanditKill;
	UDAEnemyForensicsSubsystem::DescribeEnemy(*Bandit, BanditKill);
	TestTrue(TEXT("Steel and footprints"), BanditKill.Wound == EDAForensicWound::Weapons && BanditKill.TrackMaker == EDAForensicTrackMaker::Person);
	TestFalse(TEXT("No Rootrot"), BanditKill.bRootrotTouched);

	UDAEnemyDefinition* Restless = NewObject<UDAEnemyDefinition>(GetTransientPackage());
	Restless->Faction = TEXT("Undead");
	FDADeathRecord RestlessKill;
	UDAEnemyForensicsSubsystem::DescribeEnemy(*Restless, RestlessKill);
	TestTrue(TEXT("Neither man nor beast"), RestlessKill.Wound == EDAForensicWound::Monster);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
