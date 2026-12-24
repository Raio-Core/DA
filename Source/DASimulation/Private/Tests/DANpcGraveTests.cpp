// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// NPC deaths become grave records. Pure: no world or actor.
// Run: Window > Test Automation, filter "DA.Simulation.Graves".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcTypes.h"
#include "Forensics/DAForensicsTypes.h"
#include "Forensics/DANpcDeathSiteRecorder.h"

namespace DANpcGraveTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGraveRecordTest, "DA.Simulation.Graves.DeathBecomesAGrave", DANpcGraveTests::TestFlags)
bool FDANpcGraveRecordTest::RunTest(const FString& Parameters)
{
	FDANpcRecord Npc;
	Npc.HomeLocation = FVector(10.0, 20.0, 30.0);
	Npc.DeathCause = EDANpcDeathCause::Starvation;
	FDANpcEvent Died(Npc.Id, EDANpcEventType::Died, 100.0);

	const FDADeathRecord Starved = UDANpcDeathSiteRecorder::MakeGraveRecord(Npc, Died, TEXT("Edda Wainwright, Barrow tanner"));
	TestTrue(TEXT("A grave"), Starved.Kind == EDADeathSiteKind::NpcGrave);
	TestTrue(TEXT("Starvation"), Starved.Cause == EDAForensicCause::Starvation);
	TestEqual(TEXT("At home when no place was given"), Starved.Location, Npc.HomeLocation);
	TestEqual(TEXT("Named"), Starved.VictimLabel, FString(TEXT("Edda Wainwright, Barrow tanner")));
	TestTrue(TEXT("No wound for hunger"), Starved.Wound == EDAForensicWound::None);

	Npc.DeathCause = EDANpcDeathCause::Killed;
	Died.Location = FVector(500.0, 0.0, 0.0);
	Died.Instigator = FDAPersonRef::FromNpc(FDANpcId(7));
	const FDADeathRecord Killed = UDANpcDeathSiteRecorder::MakeGraveRecord(Npc, Died, FString());
	TestTrue(TEXT("Violence"), Killed.Cause == EDAForensicCause::Violence);
	TestEqual(TEXT("Where it happened"), Killed.Location, Died.Location);
	TestTrue(TEXT("Another NPC's weapons"), Killed.Wound == EDAForensicWound::Weapons && Killed.TrackMaker == EDAForensicTrackMaker::Person);

	Npc.DeathCause = EDANpcDeathCause::OldAge;
	Died.Instigator = FDAPersonRef();
	TestTrue(TEXT("Old age"), UDANpcDeathSiteRecorder::MakeGraveRecord(Npc, Died, FString()).Cause == EDAForensicCause::OldAge);

	// World weather onto death-site weather.
	TestTrue(TEXT("Storm"), UDANpcDeathSiteRecorder::MapWeather(EDAWeatherState::Storm) == EDAForensicWeather::Storm);
	TestTrue(TEXT("Snow"), UDANpcDeathSiteRecorder::MapWeather(EDAWeatherState::Snow) == EDAForensicWeather::Snow);
	TestTrue(TEXT("Overcast is dry"), UDANpcDeathSiteRecorder::MapWeather(EDAWeatherState::Overcast) == EDAForensicWeather::Dry);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
