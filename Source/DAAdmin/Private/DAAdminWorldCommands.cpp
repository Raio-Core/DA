// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// World commands: clock, time of day, skipping time, time speed, weather, and the NPC simulation's status.
// All of them go through server-only hooks on ADAWorldEnvironment and UDANpcSimulationSubsystem.

#include "DAAdminCommands.h"
#include "DAAdminSettings.h"
#include "DANpcSimulationSubsystem.h"
#include "DASimulationSettings.h"
#include "Engine/World.h"
#include "World/DAWeather.h"
#include "World/DAWorldEnvironment.h"
#include "World/DAWorldEnvironmentSettings.h"

namespace DAAdminBuiltins
{
	static const FName CatWorld(TEXT("World"));

	static ADAWorldEnvironment* Environment(const FDAAdminContext& Ctx)
	{
		const UDAWorldEnvironmentSubsystem* Subsystem = Ctx.World ? Ctx.World->GetSubsystem<UDAWorldEnvironmentSubsystem>() : nullptr;
		return Subsystem ? Subsystem->GetEnvironment() : nullptr;
	}

	static FString EnumName(EDAWeatherState State)
	{
		return StaticEnum<EDAWeatherState>()->GetNameStringByValue(static_cast<int64>(State));
	}

	static FString EnumName(EDASeason Season)
	{
		return StaticEnum<EDASeason>()->GetNameStringByValue(static_cast<int64>(Season));
	}

	static FString EnumName(EDADayPhase Phase)
	{
		return StaticEnum<EDADayPhase>()->GetNameStringByValue(static_cast<int64>(Phase));
	}

	static bool ParseWeatherState(const FString& Word, EDAWeatherState& Out)
	{
		const UEnum* Enum = StaticEnum<EDAWeatherState>();
		for (int32 i = 0; i < DANumWeatherStates; ++i)
		{
			const EDAWeatherState State = static_cast<EDAWeatherState>(i);
			if (Enum->GetNameStringByValue(i).Equals(Word, ESearchCase::IgnoreCase))
			{
				Out = State;
				return true;
			}
		}
		return false;
	}

	static FString FormatHour(double Hour)
	{
		const int32 TotalMinutes = FMath::FloorToInt32(Hour * 60.0);
		return FString::Printf(TEXT("%02d:%02d"), (TotalMinutes / 60) % 24, TotalMinutes % 60);
	}

	static FString FormatDuration(double Seconds)
	{
		if (Seconds >= 86400.0)
		{
			return FString::Printf(TEXT("%.1f days"), Seconds / 86400.0);
		}
		if (Seconds >= 3600.0)
		{
			return FString::Printf(TEXT("%.1f hours"), Seconds / 3600.0);
		}
		return FString::Printf(TEXT("%.0f minutes"), Seconds / 60.0);
	}

	/** Exact region name first, then a unique part of one ("reach" for Region_SunderedReach). */
	static bool FindRegion(const ADAWorldEnvironment& Env, const FString& Word, FName& OutRegion, FString& OutError)
	{
		const TArray<FName> Regions = Env.GetWeatherRegions();
		FName Partial;
		int32 PartialCount = 0;
		for (const FName Region : Regions)
		{
			const FString Name = Region.ToString();
			if (Name.Equals(Word, ESearchCase::IgnoreCase))
			{
				OutRegion = Region;
				return true;
			}
			if (Name.Contains(Word, ESearchCase::IgnoreCase))
			{
				Partial = Region;
				++PartialCount;
			}
		}
		if (PartialCount == 1)
		{
			OutRegion = Partial;
			return true;
		}
		OutError = PartialCount == 0
			? FString::Printf(TEXT("No region matches \"%s\". \"da weather\" lists them."), *Word)
			: FString::Printf(TEXT("\"%s\" matches %d regions; type more of the name."), *Word, PartialCount);
		return false;
	}

	static FString ClockReport(ADAWorldEnvironment& Env)
	{
		const FDASkyState Sky = Env.GetSkyState();
		return FString::Printf(TEXT("Day %d (day %d of the year), %s. Sky %s (%s), world clock %s. Time x%.2f%s."),
			Sky.DayNumber, Sky.DayOfYear, *EnumName(Sky.Season), *FormatHour(Sky.Hour), *EnumName(Sky.Phase),
			*FormatHour(Sky.WorldHour), Env.GetTimeRatio(), Env.GetTimeRatio() <= 0.f ? TEXT(" (paused)") : TEXT(""));
	}

	void RegisterWorld(FDAAdminRegistry& R)
	{
		R.Register({TEXT("clock"), {TEXT("date")}, TEXT(""),
			TEXT("Shows the day, season, time of day and time speed."), CatWorld, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				ADAWorldEnvironment* Env = Environment(Ctx);
				return Env ? FDAAdminResult::Ok(ClockReport(*Env)) : FDAAdminResult::Fail(TEXT("No world environment in this map."));
			}});

		R.Register({TEXT("time"), {TEXT("settime")}, TEXT("<hour | hh:mm>"),
			TEXT("Moves the clock forward to a time of day (18, 6.5, 21:30): sun, moon and NPC work hours together."), CatWorld, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				ADAWorldEnvironment* Env = Environment(Ctx);
				if (!Env)
				{
					return FDAAdminResult::Fail(TEXT("No world environment in this map."));
				}
				if (Ctx.Args.Num() == 0)
				{
					return FDAAdminResult::Ok(ClockReport(*Env));
				}
				double Hour = 0.0;
				if (!DAAdmin::ParseHour(Ctx.Args.Get(0), Hour))
				{
					return FDAAdminResult::Fail(TEXT("Hour must be 0-23.99 or hh:mm, e.g. da time 21:30"));
				}
				return Env->AdminSetSkyHour(Hour)
					? FDAAdminResult::Ok(FString::Printf(TEXT("Clock set to %s."), *FormatHour(Hour)))
					: FDAAdminResult::Fail(TEXT("Could not set the time."));
			}});

		R.Register({TEXT("weather"), {TEXT("wx")}, TEXT("[state] [intensity 0-1] [length] [region]"),
			TEXT("Lists region weather, or sets it: clear, overcast, rain, storm, fog, snow. No region = everywhere."),
			CatWorld, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				ADAWorldEnvironment* Env = Environment(Ctx);
				if (!Env)
				{
					return FDAAdminResult::Fail(TEXT("No world environment in this map."));
				}

				if (Ctx.Args.Num() == 0)
				{
					const TArray<FName> Regions = Env->GetWeatherRegions();
					if (Regions.Num() == 0)
					{
						return FDAAdminResult::Ok(TEXT("No region has weather yet."));
					}
					FString Out = FString::Printf(TEXT("%d regions:"), Regions.Num());
					for (const FName Region : Regions)
					{
						FDAWeatherReport Report;
						Env->GetWeather(Region, Report);
						Out += FString::Printf(TEXT("\n  %s: %s"), *Region.ToString(), *EnumName(Report.State));
						if (Report.TransitionAlpha > 0.f)
						{
							Out += FString::Printf(TEXT(" -> %s (%.0f%%)"), *EnumName(Report.NextState), Report.TransitionAlpha * 100.f);
						}
					}
					return FDAAdminResult::Ok(Out);
				}

				EDAWeatherState State = EDAWeatherState::Clear;
				if (!ParseWeatherState(Ctx.Args.Get(0), State))
				{
					return FDAAdminResult::Fail(TEXT("State must be clear, overcast, rain, storm, fog or snow."));
				}

				// The rest can come in any order: a 0-1 number is intensity, a length has a unit, anything else is a region.
				float Intensity = 1.f;
				double Seconds = GetDefault<UDAAdminSettings>()->DefaultWeatherHours * 3600.0;
				FName Region;
				for (int32 i = 1; i < Ctx.Args.Num(); ++i)
				{
					const FString Word = Ctx.Args.Get(i);
					double Number = 0.0;
					if (Ctx.Args.GetFloat(i, Number) && Number >= 0.0 && Number <= 1.0)
					{
						Intensity = static_cast<float>(Number);
					}
					else if (!Word.IsNumeric() && DAAdmin::ParseDuration(Word, Number))
					{
						Seconds = Number;
					}
					else if (Word.Equals(TEXT("all"), ESearchCase::IgnoreCase))
					{
						Region = NAME_None;
					}
					else
					{
						FString Error;
						if (!FindRegion(*Env, Word, Region, Error))
						{
							return FDAAdminResult::Fail(Error);
						}
					}
				}

				if (!Env->AdminForceWeather(Region, State, Intensity, Seconds))
				{
					return FDAAdminResult::Fail(TEXT("No region has weather to change yet."));
				}
				return FDAAdminResult::Ok(FString::Printf(TEXT("%s at %.0f%% for %s in %s."), *EnumName(State), Intensity * 100.f,
					*FormatDuration(Seconds), Region.IsNone() ? TEXT("every region") : *Region.ToString()));
			}});

		R.Register({TEXT("sim"), {TEXT("npcs")}, TEXT(""),
			TEXT("NPC simulation status: running, living and total NPCs, simulated time, time speed."),
			CatWorld, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				const UDANpcSimulationSubsystem* Sim = Ctx.World ? Ctx.World->GetSubsystem<UDANpcSimulationSubsystem>() : nullptr;
				if (!Sim)
				{
					return FDAAdminResult::Fail(TEXT("No NPC simulation in this world."));
				}
				if (!Sim->IsSimulationRunning())
				{
					return FDAAdminResult::Ok(TEXT("NPC simulation is not running (off in Project Settings, or no settlements on this map)."));
				}
				return FDAAdminResult::Ok(FString::Printf(TEXT("NPC simulation running: %d alive of %d, %s simulated, time x%.2f, step %.0f s."),
					Sim->NumAliveNpcs(), Sim->NumNpcs(), *FormatDuration(Sim->GetSimTimeSeconds()),
					Sim->GetClock().GetTimeRatio(), Sim->GetClock().GetStepSimSeconds()));
			}});

#if DA_WITH_DEV_CHEATS
		R.Register({TEXT("skip"), {TEXT("advance")}, TEXT("<length>"),
			TEXT("Skips world time forward (30m, 6h, 2d, 1d 6h): date, season, moon and weather jump. NPCs are not fast-forwarded. Developer builds only."),
			CatWorld, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				ADAWorldEnvironment* Env = Environment(Ctx);
				double Seconds = 0.0;
				if (!Env)
				{
					return FDAAdminResult::Fail(TEXT("No world environment in this map."));
				}
				if (!DAAdmin::ParseDuration(Ctx.Args.Rest(0), Seconds))
				{
					return FDAAdminResult::Fail(TEXT("Length like 30m, 6h, 2d or \"1d 6h\" (a plain number is hours)."));
				}
				return Env->AdminAdvanceWorldTime(Seconds)
					? FDAAdminResult::Ok(FString::Printf(TEXT("Skipped %s. %s"), *FormatDuration(Seconds), *ClockReport(*Env)))
					: FDAAdminResult::Fail(TEXT("Could not skip time."));
			}});

		R.Register({TEXT("timescale"), {TEXT("timespeed")}, TEXT("<ratio | pause | reset>"),
			TEXT("World seconds per real second for everything (sky date, NPCs, spoilage). 0 or pause stops the world. Developer builds only."),
			CatWorld, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				ADAWorldEnvironment* Env = Environment(Ctx);
				if (!Env)
				{
					return FDAAdminResult::Fail(TEXT("No world environment in this map."));
				}
				const FString Word = Ctx.Args.Get(0);
				double Ratio = 0.0;
				if (Word.Equals(TEXT("pause"), ESearchCase::IgnoreCase))
				{
					Ratio = 0.0;
				}
				else if (Word.Equals(TEXT("reset"), ESearchCase::IgnoreCase))
				{
					Ratio = GetDefault<UDASimulationSettings>()->TimeRatio;
				}
				else if (!Ctx.Args.GetFloat(0, Ratio) || Ratio < 0.0)
				{
					return FDAAdminResult::Fail(FString::Printf(TEXT("Now x%.2f. Usage: da timescale <ratio | pause | reset>"), Env->GetTimeRatio()));
				}
				Ratio = FMath::Min(Ratio, static_cast<double>(GetDefault<UDAAdminSettings>()->MaxTimeRatio));
				return Env->AdminSetTimeRatio(static_cast<float>(Ratio))
					? FDAAdminResult::Ok(Ratio <= 0.0 ? FString(TEXT("World paused. \"da timescale reset\" to resume.")) : FString::Printf(TEXT("Time x%.2f."), Ratio))
					: FDAAdminResult::Fail(TEXT("Could not change the time speed."));
			}});
#endif
	}
}
