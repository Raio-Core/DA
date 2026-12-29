// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "DANpcArchetype.h"
#include "DANpcMarketEconomy.h"
#include "DANpcRoutine.h"
#include "Farming/DAFarmTypes.h"
#include "Plight/DAPlightTypes.h"
#include "Settlements/DASettlement.h"
#include "Tests/DALivelihoodTestCatalog.h"
#include "World/DAWorldTime.h"

/**
 * A whole world run headless for a year: every settlement of the Sundered Reach founded the way the map founds it, the
 * NPC simulation, the farms and (optionally) NPC market trading stepped together on one clock, with no actors, no
 * players and no rendering. Season by season it records who is alive, who is starving, how much food was eaten, how
 * many tools were made and how much grain is stored, and it checks that coin and items are conserved.
 *
 * Used by the DA.Simulation.WorldYear tests so a tuning change that starts a famine or an extinction spiral shows up
 * as a failed test instead of three weeks into a live server. Test code only.
 */
namespace DAWorldYear
{
	/** One settlement site from Data/World/sundered_reach_sites.json. */
	struct FSite
	{
		FName Id;
		/** hamlet, village, town, hold or city. */
		FName Kind;
		FName FactionId;
		FVector Location = FVector::ZeroVector;
	};

	/** Project path of the site file the editor script places settlements from. */
	FString GetSitesFilePath();

	/** Reads the site file. False (with a reason) if it is missing or not in the expected shape. */
	bool LoadSites(const FString& Path, TArray<FSite>& OutSites, FString& OutError);

	/**
	 * Who a site of Kind starts with. Mirrors the PEOPLE table in Scripts/editor/place_settlements.py (which sets the
	 * Roles of each placed ADASettlement); keep the two in step. Unknown kinds get the village list, as the script does.
	 */
	TArray<FDASettlementRole> GetFoundingRoles(FName Kind);

	/** How far homes scatter around a site of Kind, in cm. Mirrors SETTLEMENT_RADIUS in the same script. */
	float GetSettlementRadius(FName Kind);

	/** Region name the script gives a site's settlement: Region_<id>. */
	FName MakeRegion(FName SiteId);

	/** What the year runs with. The defaults are the shipped settings, apart from bNpcTrading (see below). */
	struct FConfig
	{
		/**
		 * Sim seconds per step. The server steps 60; the year test uses 300 so a year of 43 settlements runs in seconds.
		 * Needs and starvation are linear in time and every craft is input-bound, so the coarser step changes no outcome
		 * that the checks look at (DA.Simulation.WorldYear.CoarseStepMatchesServerStep compares the two).
		 */
		double StepSimSeconds = 300.0;
		/** Sim days to run. 0 = one calendar year (FDAWorldTimeRules::DaysPerYear). */
		int32 Days = 0;
		/** The calendar, for seasons. */
		FDAWorldTimeRules Time;

		/**
		 * NPCs visit their region's market every TradeIntervalSimHours, as UDANpcSimulationSubsystem does when
		 * bNpcTradingEnabled is on. Off by default in Project Settings; the year test turns it on because a shared
		 * economy is the design and the setting is meant to go on once NPC records are saved (they are now).
		 */
		bool bNpcTrading = true;
		FDANpcMarketLimits MarketLimits = FDANpcMarketLimits::Defaults();

		/** Farm rules. With no farm sites the farms do nothing, which is the placed map today. */
		FDAFarmRules FarmRules = FDAFarmRules::MakeDefaults();
		/**
		 * Sim seconds between farm steps (time adds up between them, as UDAFarmSubsystem's pass does). Rounded to whole
		 * NPC steps. A farm job is at most one per NPC per SimHoursPerJob (2 h), so half an hour loses nothing a check sees.
		 */
		double FarmStepSimSeconds = 1800.0;
		/** Each settlement gets the farm ADASettlement plans for itself (FDASettlementPlanner::PlanFarm), as on the map. */
		bool bPlanFarms = true;
		/** ADASettlement's defaults. */
		float FieldsPerResident = 2.f;
		int32 HomesPerHenRun = 2;
		/** Each settlement gets the iron seam and woodlot ADASettlement plans (FDASettlementPlanner::PlanWorkings). */
		bool bPlanWorkings = true;
		/** Neighbours share food after every step (FDANpcSharing), as UDASimulationSettings::bNpcFoodSharing does. */
		bool bFoodSharing = true;
		/** Daily routines as shipped. Off here so the older runs keep their baseline; the server has them on. */
		bool bRoutines = false;
		FDANpcRoutineRules Routines = FDANpcRoutineRules::MakeDefaults();

		/** An NPC counts as starving once Hunger has sat at zero this long (the archetypes' own death rule is separate). */
		double StarvingAfterSimHours = 48.0;

		/** Only the first N sites (0 = all), for quick runs. */
		int32 MaxSites = 0;

		/**
		 * Village plight stepped once a sim day (FDAPlightMath): settlements fall below healthy from famine, sickness,
		 * blight, broken works, raiders, beasts or lost hands, put out pleas nobody answers (there are no players) and
		 * recover or worsen on their own. With bEffectsOnWorld, raids carry food off, the sick take to bed and beasts frighten
		 * people, so the year's other checks see it. As the server runs it.
		 */
		bool bPlight = true;
		FDAPlightRules PlightRules;
	};

	/** The world at the end of one season (or at the end of the run, if it stops mid-season). */
	struct FSeasonReport
	{
		EDASeason Season = EDASeason::Spring;
		/** Sim day the report was taken at. */
		int32 Day = 0;
		int32 Alive = 0;
		int32 Dead = 0;
		/** Living NPCs at zero Hunger for StarvingAfterSimHours or longer. */
		int32 Starving = 0;
		/** Regions with nobody left alive. */
		int32 RegionsEmpty = 0;
		/** Regions where more than half of the living are starving. */
		int32 RegionsMostlyStarving = 0;
		/** Food units eaten this season, and living-NPC sim days this season (eaten / days = meals per NPC per day). */
		int64 FoodEaten = 0;
		double NpcDays = 0.0;
		/** Food units harvested or collected from farms this season. */
		int64 FoodFarmed = 0;
		/** Farm jobs done (sow, tend, harvest, feed, collect, slaughter), ripe crops that rotted, animals that died. */
		int64 FarmJobs = 0;
		int64 CropsRotted = 0;
		int64 AnimalsDied = 0;
		/** Farm animals alive at the report, and pens with none left. */
		int32 AnimalsHeld = 0;
		int32 PensEmpty = 0;
		/** Where the empty pens are: "Region_x 7, Region_y 2". Names the settlements when the check fails. */
		FString PensEmptyWhere;
		/** Ore and logs NPCs brought out of the village workings this season. */
		int64 OreWorked = 0;
		int64 LogsWorked = 0;
		/** Pickaxes and axes field hands wore out at the workings this season (they buy new ones from the smith). */
		int64 ToolsWorn = 0;
		/** Tools (pickaxes, axes) and weapons crafted this season. */
		int64 ToolsMade = 0;
		int64 WeaponsMade = 0;
		/** Units held by living NPCs, in market escrow or waiting in claims, at the report. */
		int64 FoodHeld = 0;
		int64 GrainHeld = 0;
		int64 ToolsHeld = 0;
		/** Market fills this season. */
		int64 UnitsTraded = 0;
		/** Food units neighbours gave the hungry this season. */
		int64 UnitsShared = 0;

		/** Plight: settlements below healthy at the report, the lowest wellbeing any reached this season, and what happened. */
		int32 VillagesDistressed = 0;
		float LowestWellbeing = 1.f;
		int32 Outbreaks = 0;
		int32 Raids = 0;
		int32 BeastAttacks = 0;
		int32 FellIntoDistress = 0;
		int32 Recovered = 0;
		/** Food units raiders carried off this season. */
		int64 FoodRaided = 0;
		/** Plea parts open at the report (nobody answers them in the year test). */
		int32 PleasOpen = 0;

		double MealsPerNpcDay() const { return NpcDays > 0.0 ? static_cast<double>(FoodEaten) / NpcDays : 0.0; }
	};

	struct FYearResult
	{
		int32 Sites = 0;
		int32 Founded = 0;
		int32 Days = 0;
		/** Farm animals and pens the settlements were founded with. */
		int32 AnimalsFounded = 0;
		int32 PensFounded = 0;
		TArray<FSeasonReport> Seasons;
		/** Sim day the first NPC counted as starving, -1 if none ever did. */
		double FirstStarvingDay = -1.0;
		/** Sim day half of all living NPCs were starving, -1 if never. */
		double HalfStarvingDay = -1.0;
		/** Deaths by cause over the year. */
		int32 StarvationDeaths = 0;
		/** Every coin is in a purse, an escrow, a claim, or was taken as a fee or tax, all year. */
		bool bCoinConserved = true;
		/** Items change only by crafting and eating in NPC steps and by farm work, and never in market visits. */
		bool bItemsConserved = true;
		FString ConservationError;
		/** Hash of every NPC record at the end, for determinism checks. */
		uint64 StateHash = 0;
		/** Real seconds the run took. */
		double WallSeconds = 0.0;

		/** Plight over the year: settlements that ever fell below healthy, climbed back, are still below at the end. */
		int32 VillagesDipped = 0;
		int32 VillagesRecovered = 0;
		int32 VillagesDistressedAtEnd = 0;
		/** Most settlements below healthy on any one day, and the lowest wellbeing any reached (and where). */
		int32 MostDistressedAtOnce = 0;
		float LowestWellbeing = 1.f;
		FName LowestWellbeingWhere;
		/** Settlements below healthy for this many days in a row at most. */
		int32 LongestDistressDays = 0;
		/** One line per settlement that dipped: when, how low, what hurt most, whether it came back. */
		FString PlightStory;

		/** One line per season, for the test log and the PR. */
		FString Describe() const;
	};

	/** Runs the year. Sites come from LoadSites (or a test's own list). */
	FYearResult RunYear(const FConfig& Config, const TArray<FSite>& Sites);
}

#endif // WITH_DEV_AUTOMATION_TESTS
