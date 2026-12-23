// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for NPC daily routines: the sun-hour grid, who follows which routine, what wins when an event, a shift
// and the grid want the same hour, and a day lived through in the simulation. No world needed.
// Run: Automation RunTests DA.Simulation.Routine

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcRoutine.h"
#include "Tests/DANpcSimTestData.h"

namespace DANpcRoutineTests
{
	using EActivity = EDANpcRoutineActivity;
	inline constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** The shipped rules with nothing left to chance: nobody early or late, everyone to the tavern, everyone at events. */
	FDANpcRoutineRules MakePlainRules()
	{
		FDANpcRoutineRules Rules = FDANpcRoutineRules::MakeDefaults();
		Rules.StaggerMinutes = 0.f;
		for (FDANpcRoutine& Routine : Rules.Routines)
		{
			Routine.TavernPercent = 100;
		}
		for (FDANpcTownEvent& Event : Rules.Events)
		{
			Event.AttendancePercent = 100;
		}
		return Rules;
	}

	FDANpcRecord MakeNpc(int64 Id, FName ArchetypeId, FName Faction = NAME_None)
	{
		FDANpcRecord Npc;
		Npc.Id = FDANpcId(Id);
		Npc.ArchetypeId = ArchetypeId;
		Npc.FactionId = Faction;
		Npc.DisplayName = TEXT("Edda Wainwright");
		Npc.HomeRegion = TEXT("Region_Heartland");
		return Npc;
	}

	FDANpcGridTime At(int64 Day, double GridHour)
	{
		FDANpcGridTime Out;
		Out.Day = Day;
		Out.Hour = GridHour;
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcRoutineGridTest, "DA.Simulation.Routine.GridFollowsTheSun", DANpcRoutineTests::Flags)
bool FDANpcRoutineGridTest::RunTest(const FString& Parameters)
{
	constexpr double DaySeconds = FDAWorldTimeRules::SecondsPerDay;
	FDANpcRoutineRules Rules = FDANpcRoutineRules::MakeDefaults();
	const FDAWorldTimeRules Sun;

	TestTrue(TEXT("No sun given: clock hours"), FMath::IsNearlyEqual(Rules.ToGrid(6.5 * 3600.0, nullptr).Hour, 6.5, 0.001));
	const FDANpcGridTime Midnight = Rules.ToGrid(5.0 * DaySeconds, &Sun);
	TestTrue(TEXT("Midnight is midnight"), Midnight.Day == 5 && FMath::IsNearlyZero(Midnight.Hour, 0.001));

	const double Midsummer = Sun.DaysPerYear / 4 * DaySeconds;
	const double Midwinter = Sun.DaysPerYear * 3 / 4 * DaySeconds;
	double SummerRise = 0.0, SummerSet = 0.0, WinterRise = 0.0, WinterSet = 0.0;
	FDANpcRoutineRules::GetSunHours(Sun, Midsummer, SummerRise, SummerSet);
	FDANpcRoutineRules::GetSunHours(Sun, Midwinter, WinterRise, WinterSet);
	TestTrue(TEXT("Long summer days"), SummerRise < 5.0 && SummerSet > 19.0);
	TestTrue(TEXT("Short winter days"), WinterRise > 7.0 && WinterSet < 17.0);

	for (const double Season : { Midsummer, Midwinter })
	{
		double Rise = 0.0, Set = 0.0;
		FDANpcRoutineRules::GetSunHours(Sun, Season, Rise, Set);
		TestTrue(TEXT("Sunrise is always grid hour 6"), FMath::IsNearlyEqual(Rules.ToGrid(Season + Rise * 3600.0, &Sun).Hour, 6.0, 0.01));
		TestTrue(TEXT("Sunset is always grid hour 18"), FMath::IsNearlyEqual(Rules.ToGrid(Season + Set * 3600.0, &Sun).Hour, 18.0, 0.01));
		// The sky players see agrees: the sun is on the horizon then.
		const FDASkyState Sky = FDAWorldTime::Compute(Sun, Season + Rise * 3600.0 - Sun.ToCalendarSeconds(0.0));
		TestTrue(TEXT("The drawn sun is at the horizon"), FMath::Abs(Sky.SunElevationDegrees) < 1.f);
	}

	Rules.SunFollow = 0.f;
	TestTrue(TEXT("SunFollow 0: clock hours in any season"), FMath::IsNearlyEqual(Rules.ToGrid(Midwinter + 9.0 * 3600.0, &Sun).Hour, 9.0, 0.001));

	const FDANpcGridTime Back = DANpcRoutineTests::At(3, 0.25).Shifted(-0.5);
	TestTrue(TEXT("Running early crosses midnight"), Back.Day == 2 && FMath::IsNearlyEqual(Back.Hour, 23.75, 0.001));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcRoutinePriorityTest, "DA.Simulation.Routine.FestivalBeatsWorkBeatsSleep", DANpcRoutineTests::Flags)
bool FDANpcRoutinePriorityTest::RunTest(const FString& Parameters)
{
	using namespace DANpcRoutineTests;
	DANpcSimulationTests::FTestWorldData Data;
	UDANpcArchetype* Smith = Data.AddArchetype(TEXT("Archetype_EmberCrown_Smith"));
	Smith->bWorksShifts = true;
	Smith->ShiftStartHour = 7.f;
	Smith->ShiftEndHour = 18.f;
	FDANpcRoutineRules Rules = MakePlainRules();
	const FDANpcRecord Npc = MakeNpc(1, TEXT("Archetype_EmberCrown_Smith"), TEXT("Faction_EmberCrown"));
	const FDANpcRoutine* Day = Rules.FindRoutine(Npc, *Smith);
	if (!TestNotNull(TEXT("A smith has a routine"), Day))
	{
		return false;
	}

	TestTrue(TEXT("Night: asleep"), Rules.Resolve(*Day, Npc, *Smith, At(0, 2.0)) == EActivity::Sleep);
	TestTrue(TEXT("Morning: at work"), Rules.Resolve(*Day, Npc, *Smith, At(0, 10.0)) == EActivity::Work);
	TestTrue(TEXT("Midday: a meal, shift or not"), Rules.Resolve(*Day, Npc, *Smith, At(0, 12.5)) == EActivity::EatAtHome);
	TestTrue(TEXT("Evening: supper at the tavern"), Rules.Resolve(*Day, Npc, *Smith, At(0, 18.5)) == EActivity::EatAtTavern);
	TestTrue(TEXT("Later: still there"), Rules.Resolve(*Day, Npc, *Smith, At(0, 20.0)) == EActivity::Tavern);

	// A night shift against the grid's sleeping hours.
	Smith->ShiftStartHour = 20.f;
	Smith->ShiftEndHour = 6.f;
	TestTrue(TEXT("Work beats sleep"), Rules.Resolve(*Day, Npc, *Smith, At(0, 2.0)) == EActivity::Work);
	TestTrue(TEXT("Work hours outside the shift are free"), Rules.Resolve(*Day, Npc, *Smith, At(0, 10.0)) == EActivity::Free);

	// The season feast: day 12, 13:00 to 22:00.
	TestTrue(TEXT("Festival beats night work"), Rules.Resolve(*Day, Npc, *Smith, At(12, 21.0)) == EActivity::Festival);
	Smith->ShiftStartHour = 7.f;
	Smith->ShiftEndHour = 18.f;
	TestTrue(TEXT("Festival beats day work"), Rules.Resolve(*Day, Npc, *Smith, At(12, 14.0)) == EActivity::Festival);
	TestTrue(TEXT("Festival beats sleep"), Rules.Resolve(*Day, Npc, *Smith, At(12, 21.5)) == EActivity::Festival);
	TestTrue(TEXT("Not on other days"), Rules.Resolve(*Day, Npc, *Smith, At(13, 14.0)) == EActivity::Work);
	TestTrue(TEXT("Again a season later"), Rules.Resolve(*Day, Npc, *Smith, At(36, 14.0)) == EActivity::Festival);

	Rules.Events[0].ExemptRoles.Add(TEXT("Smith"));
	TestTrue(TEXT("Exempt trades keep working"), Rules.Resolve(*Day, Npc, *Smith, At(12, 14.0)) == EActivity::Work);
	Rules.Events[0].ExemptRoles.Reset();
	Rules.Events[0].Region = TEXT("Region_Elsewhere");
	TestTrue(TEXT("Another town's feast"), Rules.Resolve(*Day, Npc, *Smith, At(12, 14.0)) == EActivity::Work);
	Rules.Events[0].Region = NAME_None;

	// The order is data.
	Rules.PriorityOrder = { EActivity::Work, EActivity::Festival, EActivity::Sleep };
	TestTrue(TEXT("Reordered: work beats the feast"), Rules.Resolve(*Day, Npc, *Smith, At(12, 14.0)) == EActivity::Work);

	FDANpcTownEvent Late;
	Late.EveryDays = 7;
	Late.FirstDay = 2;
	Late.StartHour = 22.f;
	Late.DurationHours = 4.f;
	int64 Began = -1;
	TestTrue(TEXT("Runs past midnight"), Late.IsRunning(10, 1.0, Began) && Began == 9);
	TestFalse(TEXT("Then ends"), Late.IsRunning(10, 2.5, Began));
	TestFalse(TEXT("Not before the first day"), Late.IsRunning(1, 23.0, Began));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcRoutineChoiceTest, "DA.Simulation.Routine.PresetsAndOverrides", DANpcRoutineTests::Flags)
bool FDANpcRoutineChoiceTest::RunTest(const FString& Parameters)
{
	using namespace DANpcRoutineTests;
	DANpcSimulationTests::FTestWorldData Data;
	UDANpcArchetype* Any = Data.AddArchetype(TEXT("Archetype_Any"));
	FDANpcRoutineRules Rules = MakePlainRules();
	TestEqual(TEXT("The shipped rules have no mistakes"), Rules.FindProblems().Num(), 0);

	auto IdFor = [&](const FDANpcRecord& Npc, FName Runtime = NAME_None)
	{
		const FDANpcRoutine* Found = Rules.FindRoutine(Npc, *Any, Runtime);
		return Found ? Found->RoutineId : FName();
	};
	const FDANpcRecord Smith = MakeNpc(1, TEXT("Archetype_EmberCrown_Smith"), TEXT("Faction_EmberCrown"));
	const FDANpcRecord Monk = MakeNpc(2, TEXT("Archetype_GreyCloister_Smith"), TEXT("Faction_GreyCloister"));
	const FDANpcRecord MonkFarmer = MakeNpc(3, TEXT("Archetype_GreyCloister_Farmer"), TEXT("Faction_GreyCloister"));
	const FDANpcRecord Mercenary = MakeNpc(4, TEXT("Archetype_FreeCompanies_Soldier"), TEXT("Faction_FreeCompanies"));
	TestEqual(TEXT("No preset: the default"), IdFor(Smith), FName(TEXT("Townsfolk")));
	TestEqual(TEXT("By faction"), IdFor(Monk), FName(TEXT("Devout")));
	TestEqual(TEXT("Trade beats faction"), IdFor(MonkFarmer), FName(TEXT("Farmhand")));
	TestEqual(TEXT("Both beat trade"), IdFor(Mercenary), FName(TEXT("Sellsword")));

	Any->RoutineId = TEXT("Watch");
	TestEqual(TEXT("The archetype's own beats presets"), IdFor(Monk), FName(TEXT("Watch")));
	FDANpcRoutineOverride ByName;
	ByName.NpcName = TEXT("Edda Wainwright");
	ByName.RoutineId = TEXT("Farmhand");
	FDANpcRoutineOverride ById;
	ById.NpcId = 2;
	ById.RoutineId = TEXT("NightWatch");
	Rules.NpcOverrides = { ById, ByName };
	TestEqual(TEXT("Override by ID"), IdFor(Monk), FName(TEXT("NightWatch")));
	TestEqual(TEXT("Override by name"), IdFor(Smith), FName(TEXT("Farmhand")));
	TestEqual(TEXT("Set in play beats all"), IdFor(Monk, TEXT("Townsfolk")), FName(TEXT("Townsfolk")));
	TestEqual(TEXT("A name no routine has is skipped"), IdFor(Monk, TEXT("Gone")), FName(TEXT("NightWatch")));

	Rules.NpcOverrides[0].RoutineId = TEXT("Gone");
	TestEqual(TEXT("...and reported"), Rules.FindProblems().Num(), 1);

	TMap<int64, FName> Saved;
	Saved.Add(7, TEXT("NightWatch"));
	Saved.Add(3, TEXT("Devout"));
	TArray<uint8> Bytes;
	DANpcRoutinePersistence::Write(Saved, Bytes);
	TMap<int64, FName> Loaded;
	FString Error;
	TestTrue(TEXT("Overrides load"), DANpcRoutinePersistence::Read(DANpcRoutinePersistence::SectionVersion, Bytes, Loaded, Error));
	TestTrue(TEXT("...as they were saved"), Loaded.OrderIndependentCompareEqual(Saved));
	Bytes.Pop();
	TestFalse(TEXT("A cut-short section is refused"), DANpcRoutinePersistence::Read(DANpcRoutinePersistence::SectionVersion, Bytes, Loaded, Error));
	TestEqual(TEXT("...and changes nothing"), Loaded.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcRoutineDayTest, "DA.Simulation.Routine.ADayLivedThrough", DANpcRoutineTests::Flags)
bool FDANpcRoutineDayTest::RunTest(const FString& Parameters)
{
	using namespace DANpcSimulationTests;
	using DANpcRoutineTests::EActivity;
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddBaker(Data);
	Archetype->Rest = FDANeedRule(1.f / 16.f, 1.f, 0.25f);
	Archetype->WorkRecipes.Add(FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, Bake));
	Archetype->bWorksShifts = true;

	FDANpcRoutineRules Rules = DANpcRoutineTests::MakePlainRules();
	Rules.Events.Reset();
	TMap<int64, FName> Overrides;
	FDANpcSimContext Context = Data.Context();
	Context.Routines = &Rules;
	Context.RoutineOverrides = &Overrides;

	FDANpcSimulation Sim;
	const FDANpcId Id = Sim.AddNpc(Context, BakerParams({ FDAItemAmount(Bread, 5), FDAItemAmount(Flour, 2) }));
	TArray<FDANpcEvent> Events;
	const FDANpcRecord* Npc = Sim.FindNpc(Id);

	// Steps are a minute long and the clock starts at midnight.
	RunSteps(Sim, Context, 2 * 60, &Events);
	TestTrue(TEXT("02:00: asleep, though rested and with flour to bake"), Npc->Action == EDANpcAction::Resting && Npc->Activity == EActivity::Sleep);
	RunSteps(Sim, Context, 3 * 60 - 1, &Events);
	TestEqual(TEXT("04:59: nothing eaten yet"), Npc->Inventory.CountItem(Bread), 5);
	RunSteps(Sim, Context, 6, &Events);
	TestTrue(TEXT("05:05: up"), Npc->Action == EDANpcAction::Idle && Npc->Activity == EActivity::EatAtHome);
	TestEqual(TEXT("05:05: breakfast, before real hunger"), Npc->Inventory.CountItem(Bread), 4);
	TestFalse(TEXT("No farm jobs at table"), Npc->IsFreeForJobs());

	RunSteps(Sim, Context, 5 * 60 - 5, &Events);
	TestTrue(TEXT("10:00: working"), Npc->Action == EDANpcAction::Working && Npc->Activity == EActivity::Work);
	TestEqual(TEXT("The flour was baked in the morning"), CountEvents(Events, EDANpcEventType::Crafted), 1);
	RunSteps(Sim, Context, 150, &Events);
	TestTrue(TEXT("12:30: down tools for a meal"), Npc->Action == EDANpcAction::Idle && Npc->Activity == EActivity::EatAtHome);
	RunSteps(Sim, Context, 6 * 60, &Events);
	TestTrue(TEXT("18:30: at the tavern"), Npc->Action == EDANpcAction::Idle && Npc->Activity == EActivity::EatAtTavern);
	RunSteps(Sim, Context, 210, &Events);
	TestTrue(TEXT("22:00: in bed"), Npc->Action == EDANpcAction::Resting && Npc->Activity == EActivity::Sleep);

	// Five days in all: to bed once at the start and once each evening, never worn out in between.
	RunSteps(Sim, Context, 4 * 24 * 60 + 60, &Events);
	TestEqual(TEXT("One sleep a night, no collapses"), CountEvents(Events, EDANpcEventType::StartedResting), 6);

	// A routine set in play is followed from the next step.
	Overrides.Add(Id.Value, TEXT("NightWatch"));
	RunSteps(Sim, Context, 2 * 60, &Events);
	TestTrue(TEXT("Night watch: at work in the small hours"), Npc->Activity == EActivity::Work && Npc->Action == EDANpcAction::Working);

	// Turned off, nothing of it is left.
	Rules.bEnabled = false;
	RunSteps(Sim, Context, 1, &Events);
	TestTrue(TEXT("Routines off"), Npc->Activity == EActivity::None);
	return true;
}

#endif
