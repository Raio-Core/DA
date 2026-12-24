// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Tests/DAWorldYearHarness.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcArchetypePresets.h"
#include "DANpcSharing.h"
#include "DANpcSimulation.h"
#include "DANpcTrader.h"
#include "Farming/DAFarmSimulation.h"
#include "HAL/PlatformTime.h"
#include "Items/DAInventory.h"
#include "Market/DARegionalMarket.h"

namespace DAWorldYearHarnessPrivate
{
	constexpr double SecondsPerHour = 3600.0;
	constexpr double SecondsPerDay = 24.0 * SecondsPerHour;

	/** Preset items, recipes and archetypes: what a fresh server has when no asset replaces them. */
	class FYearWorld final : public DALivelihoodTests::FPresetCatalog, public FDANpcArchetypeSource
	{
	public:
		FYearWorld()
		{
			for (const FName Id : DANpcArchetypePresets::GetIds())
			{
				Archetypes.Add(Id, TStrongObjectPtr<UDANpcArchetype>(DANpcArchetypePresets::Create(Id, Package.Get())));
			}
		}

		virtual const UDANpcArchetype* FindArchetype(FName ArchetypeId) const override
		{
			const TStrongObjectPtr<UDANpcArchetype>* Found = Archetypes.Find(ArchetypeId);
			return Found ? Found->Get() : nullptr;
		}

		TMap<FName, TStrongObjectPtr<UDANpcArchetype>> Archetypes;
	};

	/** Every unit of every item: NPC packs (the dead keep theirs), market escrow and uncollected claims. */
	struct FWorldCounter
	{
		const FDANpcSimulation& Npcs;
		const TMap<FName, FDARegionalMarket>& Markets;

		void CountItems(TMap<FName, int64>& Out, const TSet<FName>& MarketItems) const
		{
			Out.Reset();
			for (const FDANpcRecord& Npc : Npcs.GetNpcs())
			{
				for (const FDAInventorySlot& Slot : Npc.Inventory.Slots)
				{
					if (!Slot.IsEmpty())
					{
						Out.FindOrAdd(Slot.ItemId) += Slot.Count;
					}
				}
			}
			for (const TPair<FName, FDARegionalMarket>& Pair : Markets)
			{
				for (const FName Item : MarketItems)
				{
					if (const int64 Escrowed = Pair.Value.GetEscrowedItems(Item))
					{
						Out.FindOrAdd(Item) += Escrowed;
					}
				}
				for (const FDANpcRecord& Npc : Npcs.GetNpcs())
				{
					if (const FDAMarketClaims* Claims = Pair.Value.FindClaims(FDANpcTrader::MakeTraderId(Npc.Id)))
					{
						for (const FDAMarketClaimItem& Item : Claims->Items)
						{
							Out.FindOrAdd(Item.ItemId) += Item.Count;
						}
					}
				}
			}
		}

		int64 CountCoins() const
		{
			int64 Total = 0;
			for (const FDANpcRecord& Npc : Npcs.GetNpcs())
			{
				Total += Npc.Coins;
			}
			for (const TPair<FName, FDARegionalMarket>& Pair : Markets)
			{
				Total += Pair.Value.GetEscrowedCoins() + Pair.Value.GetListingFeesCollected() + Pair.Value.GetSalesTaxCollected();
				for (const FDANpcRecord& Npc : Npcs.GetNpcs())
				{
					if (const FDAMarketClaims* Claims = Pair.Value.FindClaims(FDANpcTrader::MakeTraderId(Npc.Id)))
					{
						Total += Claims->Coins;
					}
				}
			}
			return Total;
		}
	};

	int64 SumOf(const TMap<FName, int64>& Totals, const TSet<FName>& Items)
	{
		int64 Sum = 0;
		for (const FName Item : Items)
		{
			if (const int64* Found = Totals.Find(Item))
			{
				Sum += *Found;
			}
		}
		return Sum;
	}

	/** FNV-1a over raw bytes, for the end-of-year state hash. */
	void HashBytes(uint64& Hash, const void* Data, SIZE_T Size)
	{
		const uint8* Bytes = static_cast<const uint8*>(Data);
		for (SIZE_T Index = 0; Index < Size; ++Index)
		{
			Hash ^= Bytes[Index];
			Hash *= 1099511628211ull;
		}
	}

	uint64 HashNpcs(const FDANpcSimulation& Npcs)
	{
		uint64 Hash = 14695981039346656037ull;
		for (const FDANpcRecord& Npc : Npcs.GetNpcs())
		{
			const bool bAlive = Npc.IsAlive();
			HashBytes(Hash, &Npc.Id.Value, sizeof(Npc.Id.Value));
			HashBytes(Hash, &bAlive, sizeof(bAlive));
			HashBytes(Hash, &Npc.Coins, sizeof(Npc.Coins));
			HashBytes(Hash, &Npc.Needs.Hunger, sizeof(Npc.Needs.Hunger));
			HashBytes(Hash, &Npc.Needs.Rest, sizeof(Npc.Needs.Rest));
			HashBytes(Hash, &Npc.Needs.Safety, sizeof(Npc.Needs.Safety));
			for (const FDAInventorySlot& Slot : Npc.Inventory.Slots)
			{
				const uint32 NameHash = GetTypeHash(Slot.ItemId);
				HashBytes(Hash, &NameHash, sizeof(NameHash));
				HashBytes(Hash, &Slot.Count, sizeof(Slot.Count));
			}
		}
		return Hash;
	}

	const TCHAR* SeasonName(EDASeason Season)
	{
		switch (Season)
		{
		case EDASeason::Spring: return TEXT("Spring");
		case EDASeason::Summer: return TEXT("Summer");
		case EDASeason::Autumn: return TEXT("Autumn");
		case EDASeason::Winter: return TEXT("Winter");
		}
		return TEXT("?");
	}

	/** One founded settlement: its region and centre. */
	struct FSiteFounding
	{
		FName Region;
		FVector Centre = FVector::ZeroVector;
	};
}

// ---- Founding table (mirrors Scripts/editor/place_settlements.py) ----

TArray<FDASettlementRole> DAWorldYear::GetFoundingRoles(FName Kind)
{
	if (Kind == TEXT("hamlet"))
	{
		return {FDASettlementRole(TEXT("Labourer"), 2), FDASettlementRole(TEXT("Farmer"), 1), FDASettlementRole(TEXT("Cook"), 1),
			FDASettlementRole(TEXT("Carpenter"), 1)};
	}
	if (Kind == TEXT("town"))
	{
		return {FDASettlementRole(TEXT("Labourer"), 4), FDASettlementRole(TEXT("Farmer"), 2), FDASettlementRole(TEXT("Cook"), 2), FDASettlementRole(TEXT("Carpenter"), 1),
			FDASettlementRole(TEXT("Tanner"), 1), FDASettlementRole(TEXT("Smith"), 2), FDASettlementRole(TEXT("Soldier"), 3)};
	}
	if (Kind == TEXT("hold"))
	{
		return {FDASettlementRole(TEXT("Labourer"), 2), FDASettlementRole(TEXT("Farmer"), 2), FDASettlementRole(TEXT("Cook"), 1), FDASettlementRole(TEXT("Smith"), 1),
			FDASettlementRole(TEXT("Soldier"), 8)};
	}
	if (Kind == TEXT("city"))
	{
		return {FDASettlementRole(TEXT("Labourer"), 6), FDASettlementRole(TEXT("Farmer"), 3), FDASettlementRole(TEXT("Cook"), 3), FDASettlementRole(TEXT("Carpenter"), 2),
			FDASettlementRole(TEXT("Tanner"), 2), FDASettlementRole(TEXT("Smith"), 2), FDASettlementRole(TEXT("Soldier"), 6)};
	}
	// "village", and anything the script does not know.
	return {FDASettlementRole(TEXT("Labourer"), 3), FDASettlementRole(TEXT("Farmer"), 2), FDASettlementRole(TEXT("Cook"), 1), FDASettlementRole(TEXT("Carpenter"), 1),
		FDASettlementRole(TEXT("Tanner"), 1), FDASettlementRole(TEXT("Smith"), 1), FDASettlementRole(TEXT("Soldier"), 1)};
}

float DAWorldYear::GetSettlementRadius(FName Kind)
{
	if (Kind == TEXT("hamlet")) { return 2000.f; }
	if (Kind == TEXT("town")) { return 4500.f; }
	if (Kind == TEXT("hold")) { return 3500.f; }
	if (Kind == TEXT("city")) { return 6000.f; }
	return 3000.f;
}

FName DAWorldYear::MakeRegion(FName SiteId)
{
	return FName(*(TEXT("Region_") + SiteId.ToString()));
}

// ---- Report ----

FString DAWorldYear::FYearResult::Describe() const
{
	FString Out = FString::Printf(TEXT("%d sites, %d founded, %d days in %.1f s. First starving NPC: %s. Half starving: %s. Starvation deaths: %d.\n"),
		Sites, Founded, Days, WallSeconds,
		FirstStarvingDay < 0.0 ? TEXT("never") : *FString::Printf(TEXT("day %.1f"), FirstStarvingDay),
		HalfStarvingDay < 0.0 ? TEXT("never") : *FString::Printf(TEXT("day %.1f"), HalfStarvingDay),
		StarvationDeaths);
	for (const FSeasonReport& S : Seasons)
	{
		Out += FString::Printf(TEXT("  %-6s to day %3d: alive %d, dead %d, starving %d, empty regions %d, mostly-starving regions %d, ")
			TEXT("meals per NPC per day %.2f, food farmed %lld (farm jobs %lld, crops rotted %lld), animals %d (died %lld, empty pens %d), ore worked %lld, logs worked %lld, tools worn out %lld, tools made %lld, weapons made %lld, food held %lld, grain held %lld, tools held %lld, units traded %lld, units shared %lld\n"),
			DAWorldYearHarnessPrivate::SeasonName(S.Season), S.Day, S.Alive, S.Dead, S.Starving, S.RegionsEmpty, S.RegionsMostlyStarving,
			S.MealsPerNpcDay(), S.FoodFarmed, S.FarmJobs, S.CropsRotted, S.AnimalsHeld, S.AnimalsDied, S.PensEmpty, S.OreWorked, S.LogsWorked, S.ToolsWorn, S.ToolsMade, S.WeaponsMade, S.FoodHeld, S.GrainHeld, S.ToolsHeld, S.UnitsTraded, S.UnitsShared);
	}
	if (!bCoinConserved || !bItemsConserved)
	{
		Out += TEXT("  Conservation: ") + ConservationError + TEXT("\n");
	}
	return Out;
}

// ---- The run ----

DAWorldYear::FYearResult DAWorldYear::RunYear(const FConfig& Config, const TArray<FSite>& Sites)
{
	namespace P = DAWorldYearHarnessPrivate;
	const double WallStart = FPlatformTime::Seconds();

	FYearResult Result;
	P::FYearWorld World;
	FDANpcSimulation Npcs;
	FDAFarmSimulation Farms;
	TMap<FName, FDARegionalMarket> Markets;
	TMap<FName, FDANpcRegionTradeState> RegionTrade;

	FDANpcSimContext Context(World, World, 4.0);
	Context.WorldSeed = 20261217;
	Context.CalendarOffsetSeconds = Config.Time.ToCalendarSeconds(0.0);
	Context.Routines = Config.bRoutines ? &Config.Routines : nullptr;
	Context.WorldTime = &Config.Time;

	// ---- Found every settlement as ADASettlement::SeedIfEmpty does ----
	const int32 NumSites = Config.MaxSites > 0 ? FMath::Min(Config.MaxSites, Sites.Num()) : Sites.Num();
	TArray<P::FSiteFounding> Foundings;
	for (int32 SiteIndex = 0; SiteIndex < NumSites; ++SiteIndex)
	{
		const FSite& Site = Sites[SiteIndex];
		P::FSiteFounding& Founding = Foundings.AddDefaulted_GetRef();
		Founding.Region = MakeRegion(Site.Id);
		Founding.Centre = Site.Location;

		const TArray<FDASettlementRole> Roles = GetFoundingRoles(Site.Kind);
		int32 Total = 0;
		for (const FDASettlementRole& Entry : Roles)
		{
			Total += FMath::Max(0, Entry.Count);
		}
		const TArray<FVector> Homes = FDASettlementPlanner::PlanHomes(Site.Location, GetSettlementRadius(Site.Kind), Total,
			FDASettlementPlanner::HomeSeed(Founding.Region, Site.FactionId));
		int32 HomeIndex = 0;
		for (const FDASettlementRole& Entry : Roles)
		{
			const FName ArchetypeId = DANpcArchetypePresets::MakeId(Site.FactionId, Entry.Role);
			for (int32 N = 0; N < Entry.Count; ++N)
			{
				FDANpcSpawnParams Params;
				Params.ArchetypeId = ArchetypeId;
				Params.HomeRegion = Founding.Region;
				Params.HomeLocation = Homes.IsValidIndex(HomeIndex) ? Homes[HomeIndex] : Site.Location;
				++HomeIndex;
				Npcs.AddNpc(Context, Params);
			}
		}
		// The farm ADASettlement registers at begin play (bPlanFarm), with its default numbers.
		if (Config.bPlanFarms)
		{
			TArray<FDAFarmPlot> Plots;
			TArray<FDAAnimalPen> Pens;
			FDASettlementPlanner::PlanFarm(Founding.Region, Site.Location, Homes, Config.FieldsPerResident, Config.HomesPerHenRun, Plots, Pens);
			for (const FDAFarmPlot& Plot : Plots)
			{
				Farms.AddPlot(Plot);
			}
			for (const FDAAnimalPen& Pen : Pens)
			{
				Farms.AddPen(Pen);
			}
		}
		// The workings ADASettlement registers at begin play (bPlanWorkings).
		if (Config.bPlanWorkings)
		{
			TArray<FDAFarmPlot> Workings;
			FDASettlementPlanner::PlanWorkings(Founding.Region, Site.Location, Roles, Workings);
			for (const FDAFarmPlot& Working : Workings)
			{
				Farms.AddPlot(Working);
			}
		}
		Markets.FindOrAdd(Founding.Region).Initialize(Founding.Region, FDAMarketTuning());
	}
	Result.Sites = NumSites;
	Result.Founded = Npcs.NumNpcs();
	Result.PensFounded = Farms.GetPens().Num();
	for (const FDAAnimalPen& Pen : Farms.GetPens())
	{
		Result.AnimalsFounded += Pen.Animals.Num();
	}

	// ---- What the checks count ----
	TSet<FName> FoodItems;
	for (const TPair<FName, TStrongObjectPtr<UDANpcArchetype>>& Pair : World.Archetypes)
	{
		for (const FDANpcConsumable& Food : Pair.Value->Consumables)
		{
			if (Food.Need == EDANeed::Hunger && !Food.GetItemId().IsNone())
			{
				FoodItems.Add(Food.GetItemId());
			}
		}
	}
	const TSet<FName> ToolItems = {TEXT("Item_Pickaxe"), TEXT("Item_Axe")};
	const TSet<FName> WeaponItems = {TEXT("Item_Dagger"), TEXT("Item_Spear"), TEXT("Item_Sword")};
	const TSet<FName> GrainItems = {TEXT("Item_Grain")};
	const FName OreItem(TEXT("Item_IronOre"));
	const FName LogItem(TEXT("Item_Log"));
	TSet<FName> AllItems;
	for (const TPair<FName, TStrongObjectPtr<UDAItemDefinition>>& Pair : World.Items)
	{
		AllItems.Add(Pair.Key);
	}
	// Items a slaughter can give: the farm step does not report how many it placed, only that it happened.
	TMap<FName, TMap<FName, int32>> SlaughterYields;
	for (const FDAAnimalSpec& Animal : Config.FarmRules.Animals)
	{
		for (const FDAItemAmount& Yield : Animal.SlaughterYield)
		{
			SlaughterYields.FindOrAdd(Animal.Kind).FindOrAdd(Yield.GetItemId()) += Yield.Count;
		}
	}

	const P::FWorldCounter Counter{Npcs, Markets};
	const int64 CoinsAtStart = Counter.CountCoins();
	TMap<FName, int64> DayStartItems;
	Counter.CountItems(DayStartItems, AllItems);
	TMap<FName, int64> ExpectedDelta;
	TMap<FName, int64> SlaughterSlack;

	auto Fail = [&Result](bool& bFlag, const FString& Why)
	{
		if (bFlag)
		{
			bFlag = false;
			Result.ConservationError += Why + TEXT(" ");
		}
	};

	// ---- Step the year ----
	const int32 Days = Config.Days > 0 ? Config.Days : FMath::Max(1, Config.Time.DaysPerYear);
	Result.Days = Days;
	const double Dt = FMath::Max(1.0, Config.StepSimSeconds);
	const int64 TotalSteps = static_cast<int64>(FMath::CeilToDouble(Days * P::SecondsPerDay / Dt));
	const int64 StepsPerDay = FMath::Max<int64>(1, static_cast<int64>(FMath::RoundToDouble(P::SecondsPerDay / Dt)));
	const int64 StepsPerFarmStep = FMath::Max<int64>(1, static_cast<int64>(FMath::RoundToDouble(Config.FarmStepSimSeconds / Dt)));
	double FarmPending = 0.0;
	const int64 StepsPerShare = FMath::Max<int64>(1, static_cast<int64>(FMath::RoundToDouble(480.0 / Dt)));

	FSeasonReport Current;
	Current.Season = FDAWorldTime::SeasonAt(Config.Time, 0.0);
	TArray<FDANpcEvent> NpcEvents;
	TArray<FDAFarmEvent> FarmEvents;

	// The state half of a report: who is alive or starving, which regions are empty, what is held.
	auto Snapshot = [&](FSeasonReport& Report, int32 Day)
	{
		Report.Day = Day;
		Report.Alive = Report.Dead = Report.Starving = Report.RegionsEmpty = Report.RegionsMostlyStarving = 0;
		TMap<FName, int32> AliveByRegion;
		TMap<FName, int32> StarvingByRegion;
		for (const P::FSiteFounding& Founding : Foundings)
		{
			AliveByRegion.Add(Founding.Region, 0);
			StarvingByRegion.Add(Founding.Region, 0);
		}
		for (const FDANpcRecord& Npc : Npcs.GetNpcs())
		{
			if (!Npc.IsAlive())
			{
				++Report.Dead;
				continue;
			}
			++Report.Alive;
			++AliveByRegion.FindOrAdd(Npc.HomeRegion);
			if (Npc.StarvingSeconds >= Config.StarvingAfterSimHours * P::SecondsPerHour)
			{
				++Report.Starving;
				++StarvingByRegion.FindOrAdd(Npc.HomeRegion);
			}
		}
		for (const TPair<FName, int32>& Pair : AliveByRegion)
		{
			Report.RegionsEmpty += Pair.Value == 0 ? 1 : 0;
			Report.RegionsMostlyStarving += (Pair.Value > 0 && StarvingByRegion.FindRef(Pair.Key) * 2 > Pair.Value) ? 1 : 0;
		}
		Report.AnimalsHeld = Report.PensEmpty = 0;
		TMap<FName, int32> EmptyByRegion;
		for (const FDAAnimalPen& Pen : Farms.GetPens())
		{
			Report.AnimalsHeld += Pen.Animals.Num();
			if (Pen.Animals.IsEmpty())
			{
				++Report.PensEmpty;
				++EmptyByRegion.FindOrAdd(Pen.Region);
			}
		}
		Report.PensEmptyWhere.Reset();
		for (const TPair<FName, int32>& Pair : EmptyByRegion)
		{
			Report.PensEmptyWhere += FString::Printf(TEXT("%s%s %d"), Report.PensEmptyWhere.IsEmpty() ? TEXT("") : TEXT(", "), *Pair.Key.ToString(), Pair.Value);
		}
		TMap<FName, int64> Totals;
		Counter.CountItems(Totals, AllItems);
		Report.FoodHeld = P::SumOf(Totals, FoodItems);
		Report.GrainHeld = P::SumOf(Totals, GrainItems);
		Report.ToolsHeld = P::SumOf(Totals, ToolItems);
	};
	auto TakeReport = [&](int32 Day)
	{
		Snapshot(Result.Seasons.Add_GetRef(Current), Day);
		Current = FSeasonReport();
	};

	for (int64 StepIndex = 0; StepIndex < TotalSteps; ++StepIndex)
	{
		const double StartTime = Npcs.GetSimTimeSeconds();
		const EDASeason Season = FDAWorldTime::SeasonAt(Config.Time, StartTime);
		if (Season != Current.Season)
		{
			TakeReport(static_cast<int32>(StartTime / P::SecondsPerDay));
			Current.Season = Season;
		}

		// NPCs: needs, eating, crafting, starvation.
		NpcEvents.Reset();
		Npcs.Step(Context, Dt, &NpcEvents);
		for (const FDANpcEvent& Event : NpcEvents)
		{
			switch (Event.Type)
			{
			case EDANpcEventType::Ate:
				Current.FoodEaten += FoodItems.Contains(Event.Subject) ? 1 : 0;
				ExpectedDelta.FindOrAdd(Event.Subject) -= 1;
				break;
			case EDANpcEventType::Crafted:
				if (const UDARecipeDefinition* Recipe = World.FindRecipeDefinition(Event.Subject))
				{
					for (const FDAItemAmount& In : Recipe->Inputs)
					{
						ExpectedDelta.FindOrAdd(In.GetItemId()) -= In.Count;
					}
					for (const FDAItemAmount& Out : Recipe->Outputs)
					{
						ExpectedDelta.FindOrAdd(Out.GetItemId()) += Out.Count;
						Current.ToolsMade += ToolItems.Contains(Out.GetItemId()) ? Out.Count : 0;
						Current.WeaponsMade += WeaponItems.Contains(Out.GetItemId()) ? Out.Count : 0;
					}
				}
				break;
			case EDANpcEventType::Died:
				if (const FDANpcRecord* Dead = Npcs.FindNpc(Event.Npc); Dead && Dead->DeathCause == EDANpcDeathCause::Starvation)
				{
					++Result.StarvationDeaths;
				}
				break;
			default:
				break;
			}
		}

		// Neighbours feed the hungry who hold no food (UDANpcSimulationSubsystem does this once per server frame).
		// The server shares once per frame (up to 8 steps); the year shares at the same cadence.
		if (Config.bFoodSharing && (StepIndex + 1) % StepsPerShare == 0)
		{
			Current.UnitsShared += FDANpcSharing::ShareFood(World, World, Npcs).UnitsShared;
		}

		// Farms: the land is where food comes from, so this is the one step allowed to create items.
		FarmEvents.Reset();
		FarmPending += Dt;
		if ((StepIndex + 1) % StepsPerFarmStep == 0 || StepIndex + 1 == TotalSteps)
		{
			FDAFarmStepContext FarmContext(World, Npcs, Config.FarmRules, Season);
			Farms.Step(FarmContext, FarmPending, &FarmEvents);
			FarmPending = 0.0;
		}
		for (const FDAFarmEvent& Event : FarmEvents)
		{
			Current.FarmJobs += Event.Npc.IsValid() && Event.Type != EDAFarmEventType::OwnerChanged ? 1 : 0;
			Current.CropsRotted += Event.Type == EDAFarmEventType::CropRotted ? 1 : 0;
			Current.AnimalsDied += Event.Type == EDAFarmEventType::AnimalDied ? 1 : 0;
			switch (Event.Type)
			{
			case EDAFarmEventType::Harvested:
			case EDAFarmEventType::Collected:
				ExpectedDelta.FindOrAdd(Event.Subject) += Event.Count;
				Current.FoodFarmed += FoodItems.Contains(Event.Subject) ? Event.Count : 0;
				Current.OreWorked += Event.Subject == OreItem ? Event.Count : 0;
				Current.LogsWorked += Event.Subject == LogItem ? Event.Count : 0;
				break;
			case EDAFarmEventType::Fed:
				ExpectedDelta.FindOrAdd(Event.Subject) -= Event.Count;
				break;
			case EDAFarmEventType::ToolWorn:
				ExpectedDelta.FindOrAdd(Event.Subject) -= Event.Count;
				Current.ToolsWorn += Event.Count;
				break;
			case EDAFarmEventType::Slaughtered:
				if (const TMap<FName, int32>* Yields = SlaughterYields.Find(Event.Subject))
				{
					for (const TPair<FName, int32>& Yield : *Yields)
					{
						ExpectedDelta.FindOrAdd(Yield.Key) += Yield.Value;
						SlaughterSlack.FindOrAdd(Yield.Key) += Yield.Value;
					}
				}
				break;
			default:
				break;
			}
		}

		// Market visits, in ID order, each NPC once per its trade interval (UDANpcSimulationSubsystem::RunMarketVisits).
		if (Config.bNpcTrading)
		{
			const double Now = Npcs.GetSimTimeSeconds();
			for (int32 Index = 0; Index < Npcs.GetNpcs().Num(); ++Index)
			{
				FDANpcRecord* Npc = Npcs.GetMutableLivingNpc(Npcs.GetNpcs()[Index].Id);
				if (!Npc || Npc->NextTradeSimTime > Now)
				{
					continue;
				}
				const UDANpcArchetype* Archetype = World.FindArchetype(Npc->ArchetypeId);
				if (!Archetype || !Archetype->TradePolicy.bTrades)
				{
					continue;
				}
				Npc->NextTradeSimTime = Now + FMath::Max(0.1f, Archetype->TradePolicy.TradeIntervalSimHours) * P::SecondsPerHour;
				FDARegionalMarket* Market = Markets.Find(Npc->HomeRegion);
				if (!Market)
				{
					continue;
				}
				FDARegionalMarketPort Port(World, *Market);
				FDANpcVisitOptions Options;
				Options.Region = &RegionTrade.FindOrAdd(Npc->HomeRegion);
				Options.Limits = &Config.MarketLimits;
				Options.SimTimeSeconds = Now;
				const FDANpcTradeStats Stats = FDANpcTrader::Visit(World, *Archetype, *Npc, Port, Options);
				Current.UnitsTraded += Stats.UnitsBought;
			}
		}

		// Starvation watch and NPC-days.
		int32 Alive = 0;
		int32 Starving = 0;
		for (const FDANpcRecord& Npc : Npcs.GetNpcs())
		{
			if (Npc.IsAlive())
			{
				++Alive;
				Starving += Npc.StarvingSeconds >= Config.StarvingAfterSimHours * P::SecondsPerHour ? 1 : 0;
			}
		}
		Current.NpcDays += Alive * Dt / P::SecondsPerDay;
		const double DayNow = Npcs.GetSimTimeSeconds() / P::SecondsPerDay;
		if (Starving > 0 && Result.FirstStarvingDay < 0.0)
		{
			Result.FirstStarvingDay = DayNow;
		}
		if (Alive > 0 && Starving * 2 >= Alive && Result.HalfStarvingDay < 0.0)
		{
			Result.HalfStarvingDay = DayNow;
		}

		// Once a sim day: coin and items add up.
		if ((StepIndex + 1) % StepsPerDay == 0 || StepIndex + 1 == TotalSteps)
		{
			const int32 Day = static_cast<int32>(DayNow + 0.5);
			const int64 Coins = Counter.CountCoins();
			if (Coins != CoinsAtStart)
			{
				Fail(Result.bCoinConserved, FString::Printf(TEXT("Day %d: %lld coins in the world, %lld at the start."), Day, Coins, CoinsAtStart));
			}
			for (const TPair<FName, FDARegionalMarket>& Pair : Markets)
			{
				FString Why;
				if (!Pair.Value.CheckInvariants(&Why))
				{
					Fail(Result.bCoinConserved, FString::Printf(TEXT("Day %d: market %s books broke: %s"), Day, *Pair.Key.ToString(), *Why));
				}
			}
			TMap<FName, int64> DayEndItems;
			Counter.CountItems(DayEndItems, AllItems);
			for (const FName Item : AllItems)
			{
				const int64 Expected = DayStartItems.FindRef(Item) + ExpectedDelta.FindRef(Item);
				const int64 Actual = DayEndItems.FindRef(Item);
				// A slaughter into a full pack places fewer units than the yield; nothing else may differ.
				if (Actual > Expected || Actual < Expected - SlaughterSlack.FindRef(Item))
				{
					Fail(Result.bItemsConserved, FString::Printf(TEXT("Day %d: %s is %lld, expected %lld."), Day, *Item.ToString(), Actual, Expected));
				}
			}
			DayStartItems = MoveTemp(DayEndItems);
			ExpectedDelta.Reset();
			SlaughterSlack.Reset();
		}
	}
	// The calendar starts at StartHour, so the year's last few hours belong to next spring. Fold a tail shorter than a
	// day into the last full season rather than report a season nobody lived through.
	if (Current.NpcDays < FMath::Max(1, Npcs.NumAlive()) && !Result.Seasons.IsEmpty())
	{
		FSeasonReport& Last = Result.Seasons.Last();
		Last.FoodEaten += Current.FoodEaten;
		Last.FoodFarmed += Current.FoodFarmed;
		Last.FarmJobs += Current.FarmJobs;
		Last.CropsRotted += Current.CropsRotted;
		Last.AnimalsDied += Current.AnimalsDied;
		Last.NpcDays += Current.NpcDays;
		Last.OreWorked += Current.OreWorked;
		Last.LogsWorked += Current.LogsWorked;
		Last.ToolsWorn += Current.ToolsWorn;
		Last.ToolsMade += Current.ToolsMade;
		Last.WeaponsMade += Current.WeaponsMade;
		Last.UnitsTraded += Current.UnitsTraded;
		Last.UnitsShared += Current.UnitsShared;
		Snapshot(Last, Days);
	}
	else
	{
		TakeReport(Days);
	}

	Result.StateHash = P::HashNpcs(Npcs);
	Result.WallSeconds = FPlatformTime::Seconds() - WallStart;
	return Result;
}

#endif // WITH_DEV_AUTOMATION_TESTS
