// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "World/DAWorldTime.h"
#include "DANpcRoutine.generated.h"

class UDANpcArchetype;

/** A named day: what an NPC does in each of the 24 hours of the sun-hour grid. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcRoutine
{
	GENERATED_BODY()

	static constexpr int32 HoursPerDay = 24;

	FDANpcRoutine() { Hours.Init(EDANpcRoutineActivity::Free, HoursPerDay); }

	/** The name rules, overrides, archetypes and settlements pick this routine by. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	FName RoutineId;

	/** One entry per hour: entry 0 is midnight to one, entry 6 is six to seven in the morning. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, EditFixedSize, Category = "Routine")
	TArray<EDANpcRoutineActivity> Hours;

	/**
	 * On: an archetype that works shifts works its own shift hours, and the grid's Work hours outside them are free time.
	 * Off: the grid alone says when they work. Turn it off for a night routine. Farmers and labourers have no shift and
	 * always follow the grid.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	bool bUseShiftHours = true;

	/** Share of people who go to the tavern on a given day. The rest eat at home and have the evening free. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine", meta = (ClampMin = "0", ClampMax = "100", Units = "Percent"))
	int32 TavernPercent = 50;

	/** The grid's entry for an hour, Free for a missing entry. */
	EDANpcRoutineActivity GetCell(double GridHour) const;

	/** Fills FromHour up to (not including) ToHour, past midnight if ToHour is the smaller. */
	void Fill(int32 FromHour, int32 ToHour, EDANpcRoutineActivity Activity);
};

/** Gives a routine to a faction, a trade, or a trade within a faction. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcRoutineRule
{
	GENERATED_BODY()

	FDANpcRoutineRule() = default;
	FDANpcRoutineRule(FName InFaction, FName InRole, FName InRoutineId) : Faction(InFaction), Role(InRole), RoutineId(InRoutineId) {}

	/** Faction ID ("Faction_GreyCloister"). None = any. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	FName Faction;

	/** Trade ("Soldier", "Farmer"), or an archetype asset's name. None = any. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	FName Role;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	FName RoutineId;
};

/** Gives one NPC a routine of their own. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcRoutineOverride
{
	GENERATED_BODY()

	/** The NPC's ID (DA.Sim.Dump lists them). 0 = match by name instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine", meta = (ClampMin = "0"))
	int64 NpcId = 0;

	/** Full name as on the nameplate. Everyone with that name matches. Only read when NpcId is 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	FString NpcName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routine")
	FName RoutineId;
};

/** Something a town holds on a regular day: a feast, a service. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcTownEvent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event")
	FName EventId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event")
	bool bEnabled = true;

	/** What those who come are doing. Where this stands in the priority order decides whom the event draws away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event")
	EDANpcRoutineActivity Activity = EDANpcRoutineActivity::Festival;

	/** Held every this many world days. A year is 96 days unless DarkAge World Environment says otherwise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event", meta = (ClampMin = "1"))
	int32 EveryDays = 24;

	/** The first day it is held, counted from day 0 of the calendar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event", meta = (ClampMin = "0"))
	int32 FirstDay = 0;

	/** Hour on the sun-hour grid. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event", meta = (ClampMin = "0.0", ClampMax = "24.0", Units = "Hours"))
	float StartHour = 12.f;

	/** It may run past midnight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event", meta = (ClampMin = "0.0", ClampMax = "24.0", Units = "Hours"))
	float DurationHours = 8.f;

	/** Share of people who come, picked afresh each time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event", meta = (ClampMin = "0", ClampMax = "100", Units = "Percent"))
	int32 AttendancePercent = 90;

	/** Only this faction's people. None = everyone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event")
	FName Faction;

	/** Only this region's town ("Region_LowerBrant"). None = every town. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event")
	FName Region;

	/** Trades that never come, e.g. Soldier to keep the watch standing through a feast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event")
	TArray<FName> ExemptRoles;

	/** True if it is running at a grid time (Day may be the day after it began). OutDay is the day it began. */
	bool IsRunning(int64 Day, double GridHour, int64& OutDay) const;
};

/** A moment on the sun-hour grid. */
struct DASIMULATION_API FDANpcGridTime
{
	int64 Day = 0;
	/** 0 up to (not including) 24. */
	double Hour = 0.0;

	FDANpcGridTime Shifted(double ByHours) const;
};

/**
 * Every rule behind NPC daily routines, as data. Pure: the same rules, NPC and time always give the same activity, so
 * nothing about a routine is saved and an NPC nobody has simulated for a while can be placed with one call.
 * Edited in Project Settings > DarkAge NPCs.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcRoutineRules
{
	GENERATED_BODY()

	/** Off = NPCs work shifts, rest when tired and stroll otherwise, as before routines. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routines")
	bool bEnabled = true;

	// ---- Sun-hour grid ----

	/**
	 * How far the grid follows the real sun. 1 = the grid's sunrise and sunset hours always fall on the season's sunrise
	 * and sunset, so working days are long in summer and short in winter. 0 = grid hours are plain clock hours.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun-Hour Grid", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SunFollow = 1.f;

	/** The grid hour that falls on sunrise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun-Hour Grid", meta = (ClampMin = "1.0", ClampMax = "11.0", Units = "Hours"))
	float GridSunriseHour = 6.f;

	/** The grid hour that falls on sunset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun-Hour Grid", meta = (ClampMin = "13.0", ClampMax = "23.0", Units = "Hours"))
	float GridSunsetHour = 18.f;

	/** Each NPC runs up to this early or late, always by the same amount, so a town doesn't move as one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun-Hour Grid", meta = (ClampMin = "0.0", ClampMax = "120.0", Units = "Minutes"))
	float StaggerMinutes = 20.f;

	// ---- Conflicts ----

	/**
	 * Highest first. When a town event, a work shift and the grid all want the same hour, the one nearest the top wins.
	 * Drag to reorder. Meals stand above work so a shift has a midday break. Anything left out comes last.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conflicts")
	TArray<EDANpcRoutineActivity> PriorityOrder;

	// ---- Who follows what ----

	/** The routines. Add as many as you like. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routines", meta = (TitleProperty = "RoutineId"))
	TArray<FDANpcRoutine> Routines;

	/** For anyone no rule fits. None = they live as before routines. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routines")
	FName DefaultRoutineId;

	/** Presets by faction and trade. Faction and trade together beat trade alone, which beats faction alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routines", meta = (TitleProperty = "{Faction} {Role}: {RoutineId}"))
	TArray<FDANpcRoutineRule> Presets;

	/** Single NPCs with a routine of their own. Beats presets and the archetype's own routine. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Routines", meta = (TitleProperty = "{NpcId} {NpcName}: {RoutineId}"))
	TArray<FDANpcRoutineOverride> NpcOverrides;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town Events", meta = (TitleProperty = "EventId"))
	TArray<FDANpcTownEvent> Events;

	// ---- Body needs on a routine ----

	/** Rest comes back this many times faster in the routine's sleeping hours, so one night is enough. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Needs", meta = (ClampMin = "0.1", UIMax = "5.0"))
	float SleepRecoveryScale = 2.f;

	/** Rest drains at this share of the archetype's rate, so a day's waking hours don't end in a collapse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Needs", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float RestDecayScale = 0.7f;

	/** Below this Rest they go home whatever the hour (or the archetype's own threshold, if lower). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Needs", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ExhaustedBelow = 0.1f;

	/** Once sleeping hours are over they get up as soon as Rest and Safety are above this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Needs", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WakeAbove = 0.5f;

	/** At mealtimes they eat if Hunger is below this and the food would not be wasted. At other hours only when hungry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Needs", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MealEatBelow = 0.75f;

	/** The shipped routines, presets, events and order. */
	static FDANpcRoutineRules MakeDefaults();

	const FDANpcRoutine* FindById(FName RoutineId) const;

	/**
	 * The routine an NPC follows: RuntimeOverride (set in play), then NpcOverrides, the archetype's RoutineId, the most
	 * specific preset, then the default. A name no routine has is skipped. Null = none.
	 */
	const FDANpcRoutine* FindRoutine(const FDANpcRecord& Npc, const UDANpcArchetype& Archetype, FName RuntimeOverride = NAME_None) const;

	/** True if A wins an hour that B also wants. */
	bool Outranks(EDANpcRoutineActivity A, EDANpcRoutineActivity B) const;

	/** World-clock hours the sun rises and sets on the day of CalendarSeconds. Kept between 4 and 20 hours apart. */
	static void GetSunHours(const FDAWorldTimeRules& Time, double CalendarSeconds, double& OutSunrise, double& OutSunset);

	/** The grid time for a calendar time. Time null = the sun rises and sets at the grid's own hours. */
	FDANpcGridTime ToGrid(double CalendarSeconds, const FDAWorldTimeRules* Time) const;

	/** What the NPC should be doing: the grid, its shift and any town event, settled by PriorityOrder. */
	EDANpcRoutineActivity Resolve(const FDANpcRoutine& Routine, const FDANpcRecord& Npc, const UDANpcArchetype& Archetype, const FDANpcGridTime& Now) const;

	/** Mistakes a designer would want to hear about: unknown routine names, grids without 24 hours. Empty = fine. */
	TArray<FString> FindProblems() const;

	/** The trade a rule matches: a preset archetype's role, or an archetype asset's own name. */
	static FName GetRole(const FDANpcRecord& Npc);
};

/** Saves routines given to NPCs in play as one world section, beside the NPC records. Plain data in and out. */
namespace DANpcRoutinePersistence
{
	inline const FName SectionId = TEXT("DANpcRoutines");
	constexpr uint32 SectionVersion = 1;

	/** NPC ID -> routine name. Written in ID order, so the same overrides always give the same bytes. */
	DASIMULATION_API void Write(const TMap<int64, FName>& Overrides, TArray<uint8>& OutData);

	/** On failure OutOverrides is untouched and OutError says why. */
	DASIMULATION_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, TMap<int64, FName>& OutOverrides, FString& OutError);
}
