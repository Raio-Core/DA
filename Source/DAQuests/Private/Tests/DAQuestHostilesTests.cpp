// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Hunt targets from nearby spawn regions: named regions first, then nearest within the radius, filtered and capped.
// Run: Automation RunTests DA.Quests.Hostiles

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAQuestHostiles.h"
#include "Enemies/DAEnemyPresets.h"

namespace DAQuestHostilesTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAQuestNearbySpawn Spawn(FVector Location, const TCHAR* Region, TArray<FName> Ids)
	{
		FDAQuestNearbySpawn S;
		S.Location = Location;
		S.RegionName = Region;
		S.EnemyIds = MoveTemp(Ids);
		return S;
	}

	bool Any(FName) { return true; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestHostilesPickTest, "DA.Quests.Hostiles.NearestFirstNamedAlways", DAQuestHostilesTests::Flags)
bool FDAQuestHostilesPickTest::RunTest(const FString& Parameters)
{
	using namespace DAQuestHostilesTests;
	const TArray<FDAQuestNearbySpawn> Spawns = {
		Spawn(FVector(9000, 0, 0), TEXT("Far"), {TEXT("Enemy_Far")}),
		Spawn(FVector(1000, 0, 0), TEXT("Near"), {TEXT("Enemy_Near"), TEXT("Enemy_Shared")}),
		Spawn(FVector(90000, 0, 0), TEXT("Millbrook"), {TEXT("Enemy_Named")}),
		Spawn(FVector(3000, 0, 0), TEXT("Mid"), {TEXT("Enemy_Shared"), TEXT("Enemy_Mid")}),
	};
	TArray<FName> Got = DAQuestHostiles::Pick(TEXT("Millbrook"), FVector::ZeroVector, true, Spawns, 10000.f, 10, &Any);
	TestEqual(TEXT("Named, then nearest, each once"), Got,
		TArray<FName>({TEXT("Enemy_Named"), TEXT("Enemy_Near"), TEXT("Enemy_Shared"), TEXT("Enemy_Mid"), TEXT("Enemy_Far")}));

	Got = DAQuestHostiles::Pick(TEXT("Millbrook"), FVector::ZeroVector, true, Spawns, 2000.f, 10, &Any);
	TestEqual(TEXT("Radius leaves the far camps out"), Got, TArray<FName>({TEXT("Enemy_Named"), TEXT("Enemy_Near"), TEXT("Enemy_Shared")}));

	Got = DAQuestHostiles::Pick(TEXT("Millbrook"), FVector::ZeroVector, true, Spawns, 10000.f, 2, &Any);
	TestEqual(TEXT("Capped"), Got.Num(), 2);

	Got = DAQuestHostiles::Pick(TEXT("Elsewhere"), FVector::ZeroVector, false, Spawns, 10000.f, 10, &Any);
	TestTrue(TEXT("No centre and no named region: nothing, caller falls back"), Got.IsEmpty());

	Got = DAQuestHostiles::Pick(TEXT("Millbrook"), FVector::ZeroVector, true, Spawns, 10000.f, 10, [](FName Id) { return Id != FName(TEXT("Enemy_Near")); });
	TestFalse(TEXT("Filter applies"), Got.Contains(FName(TEXT("Enemy_Near"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAQuestHostilesFilterTest, "DA.Quests.Hostiles.BossesAndShyAnimalsAreNotHunts", DAQuestHostilesTests::Flags)
bool FDAQuestHostilesFilterTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Outlaws are hunts"), DAQuestHostiles::IsHuntableEnemy(TEXT("Enemy_Outlaw_EmberCrown")));
	TestTrue(TEXT("Deserters are hunts"), DAQuestHostiles::IsHuntableEnemy(TEXT("Enemy_Deserter_LastWard")));
	TestTrue(TEXT("Root-touched are hunts"), DAQuestHostiles::IsHuntableEnemy(TEXT("Enemy_Rootrot_Wretch")));
	TestTrue(TEXT("Aggressive animals are hunts"), DAQuestHostiles::IsHuntableEnemy(TEXT("Enemy_Rootrot_Boar")));
	TestFalse(TEXT("Deer are not"), DAQuestHostiles::IsHuntableEnemy(TEXT("Animal_Deer")));
	TestFalse(TEXT("Bosses are not"), DAQuestHostiles::IsHuntableEnemy(TEXT("Boss_GraftKnot")));
	TestFalse(TEXT("Unknown IDs are not"), DAQuestHostiles::IsHuntableEnemy(TEXT("Enemy_NotAThing")));

	// A boss lair's table: the boss is skipped, its followers become the hunt.
	TArray<FDAQuestNearbySpawn> Spawns;
	FDAQuestNearbySpawn Lair;
	Lair.RegionName = TEXT("Ruin");
	Lair.EnemyIds = {TEXT("Boss_SealEater"), TEXT("Enemy_Outlaw_FreeCompanies"), TEXT("Enemy_Deserter_FreeCompanies")};
	Spawns.Add(Lair);
	const TArray<FName> Got = DAQuestHostiles::Pick(TEXT("Ruin"), FVector::ZeroVector, false, Spawns, 0.f, 4, &DAQuestHostiles::IsHuntableEnemy);
	TestEqual(TEXT("Followers only"), Got, TArray<FName>({TEXT("Enemy_Outlaw_FreeCompanies"), TEXT("Enemy_Deserter_FreeCompanies")}));
	return true;
}

#endif
