// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcRoutine.h"
#include "DANpcArchetype.h"
#include "DANpcArchetypePresets.h"
#include "DASimRandom.h"
#include "Persistence/DASaveCodec.h"

namespace DANpcRoutinePrivate
{
	constexpr double DayHours = 24.0;

	/** Keeps one kind of roll from lining up with another for the same NPC. */
	constexpr uint64 StaggerSalt = 0x5354414747ull;
	constexpr uint64 TavernSalt = 0x544156ull;
	constexpr uint64 EventSalt = 0x45564E54ull;

	uint64 NpcSeed(const FDANpcRecord& Npc) { return static_cast<uint64>(Npc.Id.Value); }

	bool PercentRoll(int32 Percent, uint64 Seed)
	{
		return FDASimRandom(Seed).Index(100) < Percent;
	}
}

// ---- Routine and event ----

EDANpcRoutineActivity FDANpcRoutine::GetCell(double GridHour) const
{
	const int32 Index = FMath::FloorToInt32(GridHour);
	return Hours.IsValidIndex(Index) && Hours[Index] != EDANpcRoutineActivity::None ? Hours[Index] : EDANpcRoutineActivity::Free;
}

void FDANpcRoutine::Fill(int32 FromHour, int32 ToHour, EDANpcRoutineActivity Activity)
{
	Hours.SetNum(HoursPerDay);
	const int32 Last = ToHour > FromHour ? ToHour : ToHour + HoursPerDay;
	for (int32 Index = FromHour; Index < Last; ++Index)
	{
		Hours[Index % HoursPerDay] = Activity;
	}
}

bool FDANpcTownEvent::IsRunning(int64 Day, double GridHour, int64& OutDay) const
{
	if (!bEnabled || DurationHours <= 0.f)
	{
		return false;
	}
	const int64 Every = FMath::Max(1, EveryDays);
	// Today's, or one that began yesterday and runs past midnight.
	for (const int64 Began : { Day, Day - 1 })
	{
		if (Began < FirstDay || (Began - FirstDay) % Every != 0)
		{
			continue;
		}
		const double Into = GridHour + static_cast<double>(Day - Began) * DANpcRoutinePrivate::DayHours - StartHour;
		if (Into >= 0.0 && Into < DurationHours)
		{
			OutDay = Began;
			return true;
		}
	}
	return false;
}

FDANpcGridTime FDANpcGridTime::Shifted(double ByHours) const
{
	const double Total = Hour + ByHours;
	const double WholeDays = FMath::FloorToDouble(Total / DANpcRoutinePrivate::DayHours);
	FDANpcGridTime Out;
	Out.Day = Day + static_cast<int64>(WholeDays);
	Out.Hour = FMath::Clamp(Total - WholeDays * DANpcRoutinePrivate::DayHours, 0.0, 23.9999);
	return Out;
}

// ---- Rules ----

FDANpcRoutineRules FDANpcRoutineRules::MakeDefaults()
{
	using E = EDANpcRoutineActivity;
	FDANpcRoutineRules Rules;
	Rules.PriorityOrder = { E::Festival, E::Pray, E::EatAtHome, E::EatAtTavern, E::Work, E::Sleep, E::Tavern, E::Free };

	auto Add = [&Rules](const TCHAR* Id, int32 InTavernPercent) -> FDANpcRoutine&
	{
		FDANpcRoutine& Routine = Rules.Routines.AddDefaulted_GetRef();
		Routine.RoutineId = Id;
		Routine.TavernPercent = InTavernPercent;
		return Routine;
	};

	FDANpcRoutine& Townsfolk = Add(TEXT("Townsfolk"), 50);
	Townsfolk.Fill(21, 5, E::Sleep);
	Townsfolk.Fill(5, 6, E::EatAtHome);
	Townsfolk.Fill(7, 12, E::Work);
	Townsfolk.Fill(12, 13, E::EatAtHome);
	Townsfolk.Fill(13, 18, E::Work);
	Townsfolk.Fill(18, 19, E::EatAtTavern);
	Townsfolk.Fill(19, 21, E::Tavern);

	// Up before the sun and early to bed: the fields need the daylight.
	FDANpcRoutine& Farmhand = Add(TEXT("Farmhand"), 30);
	Farmhand.Fill(21, 4, E::Sleep);
	Farmhand.Fill(4, 5, E::EatAtHome);
	Farmhand.Fill(5, 12, E::Work);
	Farmhand.Fill(12, 13, E::EatAtHome);
	Farmhand.Fill(13, 18, E::Work);
	Farmhand.Fill(18, 19, E::EatAtTavern);
	Farmhand.Fill(19, 20, E::Tavern);

	FDANpcRoutine& Watch = Add(TEXT("Watch"), 50);
	Watch.Fill(22, 5, E::Sleep);
	Watch.Fill(5, 6, E::EatAtHome);
	Watch.Fill(6, 12, E::Work);
	Watch.Fill(12, 13, E::EatAtHome);
	Watch.Fill(13, 20, E::Work);
	Watch.Fill(20, 21, E::EatAtTavern);
	Watch.Fill(21, 22, E::Tavern);

	// Nobody has this until a preset, an override or a settlement gives it to them.
	FDANpcRoutine& NightWatch = Add(TEXT("NightWatch"), 50);
	NightWatch.bUseShiftHours = false;
	NightWatch.Fill(20, 6, E::Work);
	NightWatch.Fill(6, 7, E::EatAtHome);
	NightWatch.Fill(8, 16, E::Sleep);
	NightWatch.Fill(16, 17, E::EatAtHome);
	NightWatch.Fill(18, 19, E::EatAtTavern);

	FDANpcRoutine& Devout = Add(TEXT("Devout"), 10);
	Devout.Fill(21, 4, E::Sleep);
	Devout.Fill(4, 5, E::Pray);
	Devout.Fill(5, 6, E::EatAtHome);
	Devout.Fill(7, 12, E::Work);
	Devout.Fill(12, 13, E::Pray);
	Devout.Fill(13, 14, E::EatAtHome);
	Devout.Fill(14, 18, E::Work);
	Devout.Fill(18, 19, E::Pray);
	Devout.Fill(19, 20, E::EatAtHome);

	FDANpcRoutine& Sellsword = Add(TEXT("Sellsword"), 90);
	Sellsword.Fill(23, 6, E::Sleep);
	Sellsword.Fill(6, 7, E::EatAtHome);
	Sellsword.Fill(7, 12, E::Work);
	Sellsword.Fill(12, 13, E::EatAtHome);
	Sellsword.Fill(13, 18, E::Work);
	Sellsword.Fill(18, 19, E::EatAtTavern);
	Sellsword.Fill(19, 23, E::Tavern);

	Rules.DefaultRoutineId = TEXT("Townsfolk");
	Rules.Presets = {
		FDANpcRoutineRule(NAME_None, TEXT("Farmer"), TEXT("Farmhand")),
		FDANpcRoutineRule(NAME_None, TEXT("Labourer"), TEXT("Farmhand")),
		FDANpcRoutineRule(NAME_None, TEXT("Soldier"), TEXT("Watch")),
		// Trade beats faction, so soldiers of these two need an entry of their own to live like the rest of them.
		FDANpcRoutineRule(TEXT("Faction_GreyCloister"), TEXT("Soldier"), TEXT("Devout")),
		FDANpcRoutineRule(TEXT("Faction_FreeCompanies"), TEXT("Soldier"), TEXT("Sellsword")),
		FDANpcRoutineRule(TEXT("Faction_GreyCloister"), NAME_None, TEXT("Devout")),
		FDANpcRoutineRule(TEXT("Faction_FreeCompanies"), NAME_None, TEXT("Sellsword")),
	};

	FDANpcTownEvent& Feast = Rules.Events.AddDefaulted_GetRef();
	Feast.EventId = TEXT("SeasonFeast");
	Feast.Activity = E::Festival;
	Feast.EveryDays = 24;
	Feast.FirstDay = 12;
	Feast.StartHour = 13.f;
	Feast.DurationHours = 9.f;
	Feast.AttendancePercent = 90;

	FDANpcTownEvent& Service = Rules.Events.AddDefaulted_GetRef();
	Service.EventId = TEXT("SeventhDayPrayers");
	Service.Activity = E::Pray;
	Service.EveryDays = 7;
	Service.FirstDay = 6;
	Service.StartHour = 8.f;
	Service.DurationHours = 1.5f;
	Service.AttendancePercent = 60;
	return Rules;
}

const FDANpcRoutine* FDANpcRoutineRules::FindById(FName RoutineId) const
{
	return RoutineId.IsNone() ? nullptr : Routines.FindByPredicate([RoutineId](const FDANpcRoutine& R) { return R.RoutineId == RoutineId; });
}

FName FDANpcRoutineRules::GetRole(const FDANpcRecord& Npc)
{
	const FName PresetRole = DANpcArchetypePresets::GetRole(Npc.ArchetypeId);
	return PresetRole.IsNone() ? Npc.ArchetypeId : PresetRole;
}

const FDANpcRoutine* FDANpcRoutineRules::FindRoutine(const FDANpcRecord& Npc, const UDANpcArchetype& Archetype, FName RuntimeOverride) const
{
	if (const FDANpcRoutine* Found = FindById(RuntimeOverride))
	{
		return Found;
	}
	for (const FDANpcRoutineOverride& Entry : NpcOverrides)
	{
		const bool bMatches = Entry.NpcId > 0 ? Entry.NpcId == Npc.Id.Value : (!Entry.NpcName.IsEmpty() && Entry.NpcName == Npc.DisplayName);
		if (bMatches)
		{
			if (const FDANpcRoutine* Found = FindById(Entry.RoutineId))
			{
				return Found;
			}
		}
	}
	if (const FDANpcRoutine* Found = FindById(Archetype.RoutineId))
	{
		return Found;
	}

	const FName NpcFaction = Npc.FactionId.IsNone() ? Archetype.FactionId : Npc.FactionId;
	const FName NpcRole = GetRole(Npc);
	const FDANpcRoutine* Best = nullptr;
	int32 BestScore = -1;
	for (const FDANpcRoutineRule& Rule : Presets)
	{
		if ((!Rule.Faction.IsNone() && Rule.Faction != NpcFaction) || (!Rule.Role.IsNone() && Rule.Role != NpcRole))
		{
			continue;
		}
		const int32 Score = (Rule.Role.IsNone() ? 0 : 2) + (Rule.Faction.IsNone() ? 0 : 1);
		if (Score > BestScore)
		{
			if (const FDANpcRoutine* Found = FindById(Rule.RoutineId))
			{
				Best = Found;
				BestScore = Score;
			}
		}
	}
	return Best ? Best : FindById(DefaultRoutineId);
}

bool FDANpcRoutineRules::Outranks(EDANpcRoutineActivity A, EDANpcRoutineActivity B) const
{
	const int32 RankA = PriorityOrder.IndexOfByKey(A);
	const int32 RankB = PriorityOrder.IndexOfByKey(B);
	return RankA != INDEX_NONE && (RankB == INDEX_NONE || RankA < RankB);
}

void FDANpcRoutineRules::GetSunHours(const FDAWorldTimeRules& Time, double CalendarSeconds, double& OutSunrise, double& OutSunset)
{
	// The same sun FDAWorldTime::Compute draws: declination swings with the year, noon is at 12.
	const int32 DaysPerYear = FMath::Max(4, Time.DaysPerYear);
	const double Days = CalendarSeconds / FDAWorldTimeRules::SecondsPerDay;
	// Noon's sun for the whole day, so the grid doesn't slide while a day passes.
	const double YearDays = FMath::FloorToDouble(Days) + 0.5;
	const double Declination = FMath::DegreesToRadians(static_cast<double>(Time.AxialTiltDegrees)) * FMath::Sin(UE_DOUBLE_TWO_PI * YearDays / DaysPerYear);
	const double Latitude = FMath::DegreesToRadians(static_cast<double>(Time.LatitudeDegrees));
	const double CosHalfDay = FMath::Clamp(-FMath::Tan(Latitude) * FMath::Tan(Declination), -1.0, 1.0);
	const double HalfDay = FMath::Clamp(FMath::Acos(CosHalfDay) / UE_DOUBLE_PI * 12.0, 2.0, 10.0);
	OutSunrise = 12.0 - HalfDay;
	OutSunset = 12.0 + HalfDay;
}

FDANpcGridTime FDANpcRoutineRules::ToGrid(double CalendarSeconds, const FDAWorldTimeRules* Time) const
{
	using DANpcRoutinePrivate::DayHours;
	const double Days = CalendarSeconds / FDAWorldTimeRules::SecondsPerDay;
	const double WholeDays = FMath::FloorToDouble(Days);
	const double ClockHour = FMath::Clamp((Days - WholeDays) * DayHours, 0.0, 23.9999);

	const double GridRise = FMath::Clamp<double>(GridSunriseHour, 1.0, 11.0);
	const double GridSet = FMath::Clamp<double>(GridSunsetHour, 13.0, 23.0);
	double Rise = GridRise;
	double Set = GridSet;
	if (Time)
	{
		double SunRise = GridRise;
		double SunSet = GridSet;
		GetSunHours(*Time, CalendarSeconds, SunRise, SunSet);
		const double Follow = FMath::Clamp<double>(SunFollow, 0.0, 1.0);
		Rise = FMath::Lerp(GridRise, SunRise, Follow);
		Set = FMath::Lerp(GridSet, SunSet, Follow);
	}

	FDANpcGridTime Out;
	Out.Day = static_cast<int64>(WholeDays);
	// Night, day and evening are each stretched evenly. Midnight stays midnight, so days never drift.
	if (ClockHour < Rise)
	{
		Out.Hour = ClockHour / Rise * GridRise;
	}
	else if (ClockHour < Set)
	{
		Out.Hour = GridRise + (ClockHour - Rise) / (Set - Rise) * (GridSet - GridRise);
	}
	else
	{
		Out.Hour = GridSet + (ClockHour - Set) / (DayHours - Set) * (DayHours - GridSet);
	}
	Out.Hour = FMath::Clamp(Out.Hour, 0.0, 23.9999);
	return Out;
}

EDANpcRoutineActivity FDANpcRoutineRules::Resolve(const FDANpcRoutine& Routine, const FDANpcRecord& Npc, const UDANpcArchetype& Archetype, const FDANpcGridTime& Now) const
{
	using namespace DANpcRoutinePrivate;
	const uint64 Seed = NpcSeed(Npc);
	const double Stagger = FMath::Max(0.f, StaggerMinutes) / 60.0 * (FDASimRandom(FDASimRandom::Seed(Seed, StaggerSalt)).Unit() * 2.0 - 1.0);
	const FDANpcGridTime Mine = Now.Shifted(Stagger);

	EDANpcRoutineActivity Activity = Routine.GetCell(Mine.Hour);
	if (Routine.bUseShiftHours && Archetype.bWorksShifts)
	{
		const bool bShift = Archetype.IsShiftHour(static_cast<float>(Mine.Hour));
		if (bShift && Outranks(EDANpcRoutineActivity::Work, Activity))
		{
			Activity = EDANpcRoutineActivity::Work;
		}
		else if (!bShift && Activity == EDANpcRoutineActivity::Work)
		{
			Activity = EDANpcRoutineActivity::Free;
		}
	}

	if (Activity == EDANpcRoutineActivity::EatAtTavern || Activity == EDANpcRoutineActivity::Tavern)
	{
		if (!PercentRoll(Routine.TavernPercent, FDASimRandom::Seed(Seed, TavernSalt, static_cast<uint64>(Mine.Day))))
		{
			Activity = Activity == EDANpcRoutineActivity::EatAtTavern ? EDANpcRoutineActivity::EatAtHome : EDANpcRoutineActivity::Free;
		}
	}

	const FName NpcFaction = Npc.FactionId.IsNone() ? Archetype.FactionId : Npc.FactionId;
	for (int32 Index = 0; Index < Events.Num(); ++Index)
	{
		const FDANpcTownEvent& Event = Events[Index];
		int64 Began = 0;
		if (!Outranks(Event.Activity, Activity) || !Event.IsRunning(Mine.Day, Mine.Hour, Began)
			|| (!Event.Faction.IsNone() && Event.Faction != NpcFaction) || (!Event.Region.IsNone() && Event.Region != Npc.HomeRegion)
			|| (!Event.ExemptRoles.IsEmpty() && Event.ExemptRoles.Contains(GetRole(Npc))))
		{
			continue;
		}
		// Rolled per event and day it began, so nobody changes their mind halfway through.
		if (PercentRoll(Event.AttendancePercent, FDASimRandom::Seed(Seed, EventSalt, static_cast<uint64>(Index), static_cast<uint64>(Began))))
		{
			Activity = Event.Activity;
		}
	}
	return Activity;
}

TArray<FString> FDANpcRoutineRules::FindProblems() const
{
	TArray<FString> Problems;
	TSet<FName> Seen;
	for (const FDANpcRoutine& Routine : Routines)
	{
		const FString Name = Routine.RoutineId.ToString();
		if (Routine.RoutineId.IsNone())
		{
			Problems.Add(TEXT("a routine has no RoutineId"));
		}
		else if (Seen.Contains(Routine.RoutineId))
		{
			Problems.Add(FString::Printf(TEXT("two routines are called %s; the first is used"), *Name));
		}
		Seen.Add(Routine.RoutineId);
		if (Routine.Hours.Num() != FDANpcRoutine::HoursPerDay)
		{
			Problems.Add(FString::Printf(TEXT("routine %s has %d hours, not %d; missing hours are free time"), *Name, Routine.Hours.Num(), FDANpcRoutine::HoursPerDay));
		}
	}
	auto CheckId = [this, &Problems](FName Id, const FString& Where)
	{
		if (!FindById(Id))
		{
			Problems.Add(FString::Printf(TEXT("%s names routine %s, which does not exist"), *Where, *Id.ToString()));
		}
	};
	if (!DefaultRoutineId.IsNone())
	{
		CheckId(DefaultRoutineId, TEXT("DefaultRoutineId"));
	}
	for (const FDANpcRoutineRule& Rule : Presets)
	{
		CheckId(Rule.RoutineId, FString::Printf(TEXT("the preset for %s %s"), *Rule.Faction.ToString(), *Rule.Role.ToString()));
	}
	for (const FDANpcRoutineOverride& Entry : NpcOverrides)
	{
		CheckId(Entry.RoutineId, FString::Printf(TEXT("the override for NPC %lld %s"), Entry.NpcId, *Entry.NpcName));
	}
	return Problems;
}

// ---- Saving ----

void DANpcRoutinePersistence::Write(const TMap<int64, FName>& Overrides, TArray<uint8>& OutData)
{
	TArray<int64> Ids;
	Overrides.GetKeys(Ids);
	Ids.Sort();
	FDASaveWriter W;
	W.WriteU32(static_cast<uint32>(Ids.Num()));
	for (const int64 Id : Ids)
	{
		W.WriteI64(Id);
		W.WriteName(Overrides.FindChecked(Id));
	}
	OutData = W.GetBuffer();
}

bool DANpcRoutinePersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, TMap<int64, FName>& OutOverrides, FString& OutError)
{
	if (SavedVersion != SectionVersion)
	{
		OutError = TEXT("NPC routine section is from an unknown version");
		return false;
	}
	FDASaveReader R(Data);
	int32 Count = 0;
	TMap<int64, FName> Loaded;
	bool bGood = R.ReadCount(Count, 8);
	int64 Previous = 0;
	for (int32 Index = 0; bGood && Index < Count; ++Index)
	{
		int64 Id = 0;
		FName RoutineId;
		bGood = R.ReadI64(Id) && R.ReadName(RoutineId) && Id > Previous && !RoutineId.IsNone();
		Previous = Id;
		Loaded.Add(Id, RoutineId);
	}
	if (!bGood || !R.IsAtEnd())
	{
		OutError = TEXT("NPC routine section is damaged");
		return false;
	}
	OutOverrides = MoveTemp(Loaded);
	return true;
}
