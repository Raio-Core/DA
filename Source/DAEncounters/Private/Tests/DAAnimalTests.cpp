// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Wild animal rules: startling, herd alarm, flight, defensive temperament, grazing and the animal presets.
// Pure: no world or actor. Run: Automation RunTests DA.Encounters.Animals

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Enemies/DAAnimalBrain.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Enemies/DASpawnTable.h"
#include "UObject/Package.h"

namespace DAAnimalTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAWildAnimalRules Rules(EDAAnimalTemperament Temperament)
	{
		FDAWildAnimalRules R;
		R.bIsAnimal = true;
		R.Temperament = Temperament;
		R.StartleRadius = 1000.f;
		R.FleeDistance = 3000.f;
		R.MinFleeSeconds = 5.f;
		R.GrazeRadius = 500.f;
		R.GrazeStepSeconds = 4.f;
		R.FleeBelowHealth = 0.25f;
		return R;
	}

	FDAAnimalInput Calm(double Now)
	{
		FDAAnimalInput In;
		In.Now = Now;
		In.Self = FVector(0, 0, 0);
		In.Home = FVector(0, 0, 0);
		In.Roll = 0x12345678u;
		return In;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAnimalSkittishFleesTest, "DA.Encounters.Animals.SkittishFleesAwayAndWarnsHerd", DAAnimalTests::Flags)
bool FDAAnimalSkittishFleesTest::RunTest(const FString& Parameters)
{
	namespace T = DAAnimalTests;
	const FDAWildAnimalRules R = T::Rules(EDAAnimalTemperament::Skittish);
	FDAAnimalBrain Brain;

	FDAAnimalDecision D = Brain.Think(R, T::Calm(0.0));
	TestTrue(TEXT("Calm animal grazes"), D.Mood == EDAAnimalMood::Grazing);

	FDAAnimalInput Scared = T::Calm(1.0);
	Scared.bThreatNear = true;
	Scared.Threat = FVector(500, 0, 0);
	D = Brain.Think(R, Scared);
	TestTrue(TEXT("Startled animal flees"), D.Mood == EDAAnimalMood::Fleeing);
	TestTrue(TEXT("It moves"), D.bMove);
	TestTrue(TEXT("Away from the threat"), D.Destination.X < 0.0);
	TestTrue(TEXT("Warns the herd the first time"), D.bRaiseAlarm);

	Scared.Now = 1.5;
	D = Brain.Think(R, Scared);
	TestFalse(TEXT("Does not warn again while already running"), D.bRaiseAlarm);

	// Threat gone, but the minimum flight time is not up.
	D = Brain.Think(R, T::Calm(3.0));
	TestTrue(TEXT("Keeps running for MinFleeSeconds"), D.Mood == EDAAnimalMood::Fleeing);

	D = Brain.Think(R, T::Calm(10.0));
	TestTrue(TEXT("Settles back to grazing"), D.Mood == EDAAnimalMood::Grazing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAnimalHerdAlarmTest, "DA.Encounters.Animals.HerdAlarmSetsOthersRunning", DAAnimalTests::Flags)
bool FDAAnimalHerdAlarmTest::RunTest(const FString& Parameters)
{
	namespace T = DAAnimalTests;
	const FDAWildAnimalRules R = T::Rules(EDAAnimalTemperament::Skittish);
	FDAAnimalBrain Brain;

	FDAAnimalInput Alarmed = T::Calm(10.0);
	Alarmed.HerdAlarmTime = 9.0;
	Alarmed.HerdThreat = FVector(0, 800, 0);
	FDAAnimalDecision D = Brain.Think(R, Alarmed);
	TestTrue(TEXT("Hears the alarm and runs"), D.Mood == EDAAnimalMood::Fleeing);
	TestTrue(TEXT("Away from the threat it heard about"), D.Destination.Y < 0.0);
	TestFalse(TEXT("A second-hand alarm is not passed on (no echo)"), D.bRaiseAlarm);

	FDAAnimalBrain Other;
	FDAAnimalInput Stale = T::Calm(30.0);
	Stale.HerdAlarmTime = 30.0 - FDAAnimalBrain::AlarmFreshSeconds - 1.0;
	TestTrue(TEXT("A stale alarm is ignored"), Other.Think(R, Stale).Mood == EDAAnimalMood::Grazing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAnimalDefensiveTest, "DA.Encounters.Animals.DefensiveFightsWhenHurtFleesWhenBeaten", DAAnimalTests::Flags)
bool FDAAnimalDefensiveTest::RunTest(const FString& Parameters)
{
	namespace T = DAAnimalTests;
	const FDAWildAnimalRules R = T::Rules(EDAAnimalTemperament::Defensive);
	FDAAnimalBrain Brain;

	FDAAnimalInput Near = T::Calm(1.0);
	Near.bThreatNear = true;
	Near.Threat = FVector(300, 0, 0);
	TestTrue(TEXT("A boar ignores a passer-by"), Brain.Think(R, Near).Mood == EDAAnimalMood::Grazing);

	Near.Now = 2.0;
	Near.LastHurtTime = 1.9;
	Near.HealthFraction = 0.8f;
	TestTrue(TEXT("Hurt, it fights"), Brain.Think(R, Near).Mood == EDAAnimalMood::Fighting);

	Near.Now = 3.0;
	Near.LastHurtTime = 2.9;
	Near.HealthFraction = 0.2f;
	const FDAAnimalDecision D = Brain.Think(R, Near);
	TestTrue(TEXT("Badly hurt, it runs"), D.Mood == EDAAnimalMood::Fleeing);
	TestTrue(TEXT("Away from the hunter"), D.Destination.X < 0.0);

	FDAAnimalBrain Wolf;
	TestTrue(TEXT("Aggressive animals always hand over to the enemy brain"),
		Wolf.Think(T::Rules(EDAAnimalTemperament::Aggressive), T::Calm(0.0)).Mood == EDAAnimalMood::Fighting);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAnimalGeometryTest, "DA.Encounters.Animals.GrazeAndFleePoints", DAAnimalTests::Flags)
bool FDAAnimalGeometryTest::RunTest(const FString& Parameters)
{
	const FVector Centre(1000, 1000, 50);
	for (uint32 Roll : {0u, 0xFFFFFFFFu, 0x8000C000u, 0x12345678u, 0xDEADBEEFu})
	{
		const FVector P = FDAAnimalBrain::PickGrazePoint(Centre, 500.f, Roll);
		TestTrue(TEXT("Graze point within radius"), FVector::Dist2D(P, Centre) <= 500.0 + KINDA_SMALL_NUMBER);
		TestEqual(TEXT("Graze point keeps height"), P.Z, Centre.Z);
		TestTrue(TEXT("Same roll, same point"), P.Equals(FDAAnimalBrain::PickGrazePoint(Centre, 500.f, Roll)));
	}

	const FVector Self(0, 0, 0);
	const FVector Threat(-500, 0, 0);
	const FVector Alone = FDAAnimalBrain::PickFleePoint(Self, Threat, 3000.f, false, FVector::ZeroVector);
	TestTrue(TEXT("Runs straight away"), Alone.X > 0.0 && FMath::IsNearlyZero(Alone.Y, 1.0));
	TestTrue(TEXT("Ends about FleeDistance from the threat"), FMath::IsNearlyEqual(FVector::Dist2D(Alone, Threat), 3000.0, 1.0));

	// A herd behind the threat must not draw the animal back towards it.
	const FVector WithHerdBehind = FDAAnimalBrain::PickFleePoint(Self, Threat, 3000.f, true, FVector(-2000, 0, 0));
	TestTrue(TEXT("Never runs back towards the threat"), WithHerdBehind.X > 0.0);

	const FVector WithHerdBeside = FDAAnimalBrain::PickFleePoint(Self, Threat, 3000.f, true, FVector(0, 2000, 0));
	TestTrue(TEXT("Veers towards the herd"), WithHerdBeside.Y > 0.0 && WithHerdBeside.X > 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAnimalPresetsTest, "DA.Encounters.Animals.PresetsAreHuntable", DAAnimalTests::Flags)
bool FDAAnimalPresetsTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Id : {TEXT("Animal_Deer"), TEXT("Animal_Hare"), TEXT("Animal_Boar"), TEXT("Animal_Bear"), TEXT("Animal_Fox"), TEXT("Animal_Horse"), TEXT("Enemy_Wolf")})
	{
		const UDAEnemyDefinition* Def = DAEnemyPresets::FindPreset(Id);
		if (!TestNotNull(Id, Def))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s is an animal"), Id), Def->IsAnimal());
		TestEqual(*FString::Printf(TEXT("%s validates"), Id), Def->Validate(), FString());
		TestEqual(*FString::Printf(TEXT("%s drops no coin"), Id), Def->Loot.MaxCoins, 0);
		bool bMeat = false;
		for (const FDALootEntry& Entry : Def->Animal.ButcheryYield.Entries)
		{
			bMeat |= Entry.Item.GetItemId() == FName(TEXT("Item_RawMeat"));
		}
		TestTrue(*FString::Printf(TEXT("%s yields meat"), Id), bMeat);
	}
	const UDAEnemyDefinition* Deer = DAEnemyPresets::FindPreset(TEXT("Animal_Deer"));
	if (Deer)
	{
		TestTrue(TEXT("A deer outruns a sprinting player (600 cm/s)"), Deer->Animal.FleeSpeed > 600.f);
	}

	UDASpawnTable* Table = DAEnemyPresets::CreateHuntingGroundsTable(GetTransientPackage());
	if (TestNotNull(TEXT("Hunting table"), Table))
	{
		for (const FDASpawnEntry& Entry : Table->Entries)
		{
			TestNotNull(*FString::Printf(TEXT("%s is a known preset"), *Entry.GetEnemyId().ToString()), DAEnemyPresets::FindDefinition(Entry.GetEnemyId()));
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
