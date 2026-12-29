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
#include "Plight/DAPlight.h"
#include "VillageHealth/DAVillageHealth.h"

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

	/** One founded settlement: its region and centre, and what its plight reads. */
	struct FSiteFounding
	{
		FName Region;
		FName Faction;
		FName Kind;
		FVector Centre = FVector::ZeroVector;
		int32 Founded = 0;
		int32 Soldiers = 0;
		float IsolationKm = 0.f;
	};

	/** Per settlement, over the year: for the plight story line. */
	struct FPlightTrack
	{
		int32 FirstDipDay = -1;
		int32 DistressDays = 0;
		int32 LongestRun = 0;
		int32 Run = 0;
		float Lowest = 1.f;
		int32 LowestDay = 0;
		EDAPlightCause WorstAtLowest = EDAPlightCause::Famine;
	};

	bool IsBigSettlement(FName Kind)
	{
		return Kind == TEXT("town") || Kind == TEXT("hold") || Kind == TEXT("city");
	}

	/** Which of the living are sick today: stable per NPC and day, so the same people stay abed through a day. */
	bool IsSickToday(int64 NpcId, int64 Day, float SickShare)
	{
		uint64 X = static_cast<uint64>(NpcId) * 0x9E3779B97F4A7C15ull ^ static_cast<uint64>(Day / 3) * 0xC2B2AE3D27D4EB4Full;
		X ^= X >> 29;
		X *= 0xBF58476D1CE4E5B9ull;
		X ^= X >> 32;
		return static_cast<float>(X & 0xFFFFFF) / 16777216.f < SickShare;
	}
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
	for (const FSeasonReport& S : Seasons)
	{
		Out += FString::Printf(TEXT("  Plight %-6s: below healthy at the end %d, fell %d, recovered %d, lowest wellbeing %.2f, outbreaks %d, raids %d (food carried off %lld), beast attacks %d, plea parts open %d\n"),
			DAWorldYearHarnessPrivate::SeasonName(S.Season), S.VillagesDistressed, S.FellIntoDistress, S.Recovered, S.LowestWellbeing, S.Outbreaks, S.Raids, S.FoodRaided, S.BeastAttacks, S.PleasOpen);
	}
	Out += FString::Printf(TEXT("  Plight year: %d of %d settlements fell below healthy, %d recovered, %d still below at the end, at most %d at once, longest spell %d days, lowest %.2f (%s)\n"),
		VillagesDipped, Sites, VillagesRecovered, VillagesDistressedAtEnd, MostDistressedAtOnce, LongestDistressDays, LowestWellbeing, *LowestWellbeingWhere.ToString());
	Out += PlightStory;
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
		Founding.Faction = Site.FactionId;
		Founding.Kind = Site.Kind;
		Founding.Centre = Site.Location;

		const TArray<FDASettlementRole> Roles = GetFoundingRoles(Site.Kind);
		int32 Total = 0;
		for (const FDASettlementRole& Entry : Roles)
		{
			Total += FMath::Max(0, Entry.Count);
			Founding.Soldiers += Entry.Role == TEXT("Soldier") ? FMath::Max(0, Entry.Count) : 0;
		}
		Founding.Founded = Total;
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
	// Plight: each settlement's troubles, and how far it is from a town, hold or city (where help and the watch are).
	for (P::FSiteFounding& Founding : Foundings)
	{
		if (P::IsBigSettlement(Founding.Kind))
		{
			continue;
		}
		double Nearest = -1.0;
		for (const P::FSiteFounding& Other : Foundings)
		{
			if (&Other != &Founding && P::IsBigSettlement(Other.Kind))
			{
				const double Km = FVector::Dist2D(Founding.Centre, Other.Centre) / 100000.0;
				Nearest = Nearest < 0.0 ? Km : FMath::Min(Nearest, Km);
			}
		}
		Founding.IsolationKm = static_cast<float>(Nearest < 0.0 ? 5.0 : Nearest);
	}
	TMap<FName, FDAVillagePlight> Plights;
	TMap<FName, P::FPlightTrack> PlightTracks;
	TMap<FName, TArray<double>> RottedAt;
	if (Config.bPlight)
	{
		for (const P::FSiteFounding& Founding : Foundings)
		{
			FDAPlightMath::Found(Plights.Add(Founding.Region), Founding.Region, Founding.Faction, Founding.Centre, Context.WorldSeed, Config.PlightRules);
			PlightTracks.Add(Founding.Region);
		}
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

	// One sim day of plight for every settlement: read what the simulation holds, step, apply what the day did to the world
	// (raiders carry food off, the sick lie abed, beasts frighten people) and keep the books straight for the checks.
	const FDAVillageHealthRules HealthRules;
	auto StepPlight = [&](int32 Day, EDASeason Season)
	{
		const double Now = Npcs.GetSimTimeSeconds();
		const int32 SeasonIndex = static_cast<int32>(Season);
		TMap<FName, FDAVillageHealthInputs> Counts;
		for (const P::FSiteFounding& Place : Foundings)
		{
			Counts.Add(Place.Region);
		}
		FDAVillageHealthMath::GatherNpcs(Npcs, GrainItems, HealthRules, [](FName ArchetypeId) { return DANpcArchetypePresets::GetRole(ArchetypeId); }, Counts);
		FDAVillageHealthMath::GatherPlots(Farms.GetPlots(), Counts);
		TMap<FName, int64> FoodByRegion;
		for (const FDANpcRecord& Holder : Npcs.GetNpcs())
		{
			if (Holder.IsAlive())
			{
				int64& Food = FoodByRegion.FindOrAdd(Holder.HomeRegion);
				for (const FName Item : FoodItems)
				{
					Food += Holder.Inventory.CountItem(Item);
				}
			}
		}
		const float Weather = FDAPlightMath::SeasonalWeather(Config.PlightRules.Seed, Day, SeasonIndex);
		int32 Distressed = 0;
		for (const P::FSiteFounding& Place : Foundings)
		{
			FDAVillagePlight& Plight = Plights.FindChecked(Place.Region);
			FDAPlightInputs In;
			In.Health = Counts.FindChecked(Place.Region);
			In.Levels = FDAVillageHealthMath::Compute(Place.Region, In.Health, HealthRules);
			In.Founded = Place.Founded;
			In.Homes = Place.Founded;
			In.Soldiers = 0;
			In.FoodHeld = FoodByRegion.FindRef(Place.Region);
			TArray<double>& Rotted = RottedAt.FindOrAdd(Place.Region);
			Rotted.RemoveAll([Now](double When) { return Now - When > 72.0 * P::SecondsPerHour; });
			In.RottedPlots = Rotted.Num();
			In.SeasonIndex = SeasonIndex;
			In.WeatherSeverity = Weather;
			In.IsolationKm = Place.IsolationKm;
			// Soldiers still alive.
			for (const FDANpcRecord& Person : Npcs.GetNpcs())
			{
				if (Person.IsAlive() && Person.HomeRegion == Place.Region && DANpcArchetypePresets::GetRole(Person.ArchetypeId) == TEXT("Soldier"))
				{
					++In.Soldiers;
				}
			}
			const FDAPlightDayResult DayResult = FDAPlightMath::Step(Plight, In, Config.PlightRules, 1.0, Now);
			Current.Outbreaks += DayResult.bOutbreak ? 1 : 0;
			Current.Raids += DayResult.bRaid ? 1 : 0;
			Current.BeastAttacks += DayResult.bBeastAttack ? 1 : 0;
			Current.FellIntoDistress += DayResult.bFellIntoDistress ? 1 : 0;
			Current.Recovered += DayResult.bRecovered ? 1 : 0;
			Current.LowestWellbeing = FMath::Min(Current.LowestWellbeing, Plight.Wellbeing);

			// The world feels it.
			for (int32 Index = 0; Index < Npcs.GetNpcs().Num(); ++Index)
			{
				FDANpcRecord* Villager = Npcs.GetMutableLivingNpc(Npcs.GetNpcs()[Index].Id);
				if (!Villager || Villager->HomeRegion != Place.Region)
				{
					continue;
				}
				if (DayResult.FoodTakenShare > 0.f)
				{
					for (const FName Item : FoodItems)
					{
						const int32 Held = Villager->Inventory.CountItem(Item);
						const int32 Taken = FMath::Min(Held, FMath::FloorToInt(static_cast<double>(Held) * DayResult.FoodTakenShare + 0.5));
						if (Taken > 0 && Villager->Inventory.RemoveItem(Item, Taken) == EDAInventoryResult::Success)
						{
							ExpectedDelta.FindOrAdd(Item) -= Taken;
							Current.FoodRaided += Taken;
						}
					}
				}
				if (DayResult.RestDrain > 0.f && P::IsSickToday(Villager->Id.Value, Day, Plight.SickShare))
				{
					Villager->Needs.Rest = FMath::Max(0.f, Villager->Needs.Rest - DayResult.RestDrain);
				}
				if (DayResult.FearDrop > 0.f)
				{
					Villager->Needs.Safety = FMath::Max(0.f, Villager->Needs.Safety - DayResult.FearDrop);
				}
			}

			P::FPlightTrack& Track = PlightTracks.FindChecked(Place.Region);
			if (Plight.bDistressed)
			{
				++Distressed;
				++Track.DistressDays;
				Track.Run += 1;
				Track.LongestRun = FMath::Max(Track.LongestRun, Track.Run);
				Track.FirstDipDay = Track.FirstDipDay < 0 ? Day : Track.FirstDipDay;
			}
			else
			{
				Track.Run = 0;
			}
			if (Plight.Wellbeing < Track.Lowest)
			{
				Track.Lowest = Plight.Wellbeing;
				Track.LowestDay = Day;
				Track.WorstAtLowest = Plight.GetWorstCause();
			}
			if (Plight.Wellbeing < Result.LowestWellbeing)
			{
				Result.LowestWellbeing = Plight.Wellbeing;
				Result.LowestWellbeingWhere = Place.Region;
			}
		}
		Result.MostDistressedAtOnce = FMath::Max(Result.MostDistressedAtOnce, Distressed);
	};

	// The plight half of a report: who is below healthy now, and how many pleas they have out.
	auto SnapshotPlight = [&](FSeasonReport& Report)
	{
		Report.VillagesDistressed = Report.PleasOpen = 0;
		if (!Config.bPlight)
		{
			return;
		}
		TMap<FName, int32> LivingByRegion;
		for (const FDANpcRecord& Record : Npcs.GetNpcs())
		{
			LivingByRegion.FindOrAdd(Record.HomeRegion) += Record.IsAlive() ? 1 : 0;
		}
		for (const TPair<FName, FDAVillagePlight>& Entry : Plights)
		{
			Report.VillagesDistressed += Entry.Value.bDistressed ? 1 : 0;
			TArray<FDAPlightPlea> Pleas;
			FDAPlightMath::BuildPleas(Entry.Value, LivingByRegion.FindRef(Entry.Key), TEXT("Item_Bread"), Config.PlightRules,
				[&World](FName ItemId) { return World.FindItemDefinition(ItemId) != nullptr; }, Pleas);
			Report.PleasOpen += Pleas.Num();
		}
	};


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
		FSeasonReport& Report = Result.Seasons.Add_GetRef(Current);
		Snapshot(Report, Day);
		SnapshotPlight(Report);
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
			if (Config.bPlight && Event.Type == EDAFarmEventType::CropRotted)
			{
				if (const FDAFarmPlot* Plot = Farms.FindPlot(Event.Site))
				{
					RottedAt.FindOrAdd(Plot->Region).Add(Npcs.GetSimTimeSeconds());
				}
			}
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

		// Once a sim day: village plight, then coin and items add up.
		if ((StepIndex + 1) % StepsPerDay == 0 || StepIndex + 1 == TotalSteps)
		{
			const int32 Day = static_cast<int32>(DayNow + 0.5);
			if (Config.bPlight)
			{
				StepPlight(Day, Season);
			}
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
		Last.Outbreaks += Current.Outbreaks;
		Last.Raids += Current.Raids;
		Last.BeastAttacks += Current.BeastAttacks;
		Last.FellIntoDistress += Current.FellIntoDistress;
		Last.Recovered += Current.Recovered;
		Last.FoodRaided += Current.FoodRaided;
		Last.LowestWellbeing = FMath::Min(Last.LowestWellbeing, Current.LowestWellbeing);
		Snapshot(Last, Days);
		SnapshotPlight(Last);
	}
	else
	{
		TakeReport(Days);
	}

	// The year's plight, settlement by settlement.
	for (const P::FSiteFounding& Place : Foundings)
	{
		const FDAVillagePlight* Plight = Plights.Find(Place.Region);
		const P::FPlightTrack* Track = PlightTracks.Find(Place.Region);
		if (!Plight || !Track)
		{
			continue;
		}
		Result.VillagesDipped += Plight->Episodes > 0 ? 1 : 0;
		Result.VillagesRecovered += Plight->Recoveries > 0 ? 1 : 0;
		Result.VillagesDistressedAtEnd += Plight->bDistressed ? 1 : 0;
		Result.LongestDistressDays = FMath::Max(Result.LongestDistressDays, Track->LongestRun);
		if (Plight->Episodes > 0)
		{
			Result.PlightStory += FString::Printf(TEXT("    %s (%s): first below healthy day %d, %d time(s), %d day(s) in all (longest %d), lowest %.2f on day %d (%s), %s\n"),
				*Place.Region.ToString(), *Place.Kind.ToString(), Track->FirstDipDay, Plight->Episodes, Track->DistressDays, Track->LongestRun,
				Track->Lowest, Track->LowestDay, FDAPlightMath::CauseName(Track->WorstAtLowest),
				Plight->bDistressed ? *FString::Printf(TEXT("still %s at the end"), FDAPlightMath::BandName(Plight->GetBand(Config.PlightRules.Wellbeing))) : TEXT("recovered"));
		}
	}

	Result.StateHash = P::HashNpcs(Npcs);
	Result.WallSeconds = FPlatformTime::Seconds() - WallStart;
	return Result;
}

#endif // WITH_DEV_AUTOMATION_TESTS
