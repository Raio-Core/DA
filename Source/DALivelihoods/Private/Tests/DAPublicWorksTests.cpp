// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Public works: repair rounds and conservation, damage and condition lines, wear, seeded floods, sieges, villages paying
// toward repairs, the mill's conversion, fouled wells, effect queries and the save section.
// Run: Automation RunTests DA.Livelihoods.PublicWorks

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcArchetype.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulation.h"
#include "Items/DAInventory.h"
#include "PublicWorks/DAPublicWorks.h"
#include "PublicWorks/DAPublicWorksPersistence.h"
#include "Tests/DALivelihoodTestCatalog.h"

namespace DAPublicWorksTests
{
	const FName PwRegion(TEXT("Region_PublicWorksTest"));
	const FName PwOtherRegion(TEXT("Region_PublicWorksElsewhere"));
	const FName PwPlank(TEXT("Item_Plank"));
	const FName PwStone(TEXT("Item_Stone"));
	const FName PwIron(TEXT("Item_IronIngot"));
	const FName PwGrain(TEXT("Item_Grain"));
	const FName PwBread(TEXT("Item_Bread"));
	const FName PwSalt(TEXT("Item_Salt"));

	/** Preset items plus preset archetypes, standing in for the catalog and NPC subsystems. */
	class FPwWorld : public DALivelihoodTests::FPresetCatalog, public FDANpcArchetypeSource
	{
	public:
		FPwWorld()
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

		FDANpcId AddPwVillager(FDANpcSimulation& Npcs, const TCHAR* Role, const TCHAR* Name, FName Home)
		{
			FDANpcSimContext SimContext(*this, *this, 4.0);
			FDANpcSpawnParams Params;
			Params.ArchetypeId = DANpcArchetypePresets::MakeId(TEXT("Faction_EmberCrown"), Role);
			Params.DisplayName = Name;
			Params.HomeRegion = Home;
			return Npcs.AddNpc(SimContext, Params);
		}

		TMap<FName, TStrongObjectPtr<UDANpcArchetype>> Archetypes;
	};

	/** A bridge with no wear or floods unless a test sets them, so numbers are exact. */
	FDAPublicWorkDefinitionData MakeBridge(const TCHAR* Id, float Integrity = 0.f)
	{
		FDAPublicWorkDefinitionData Def = FDAPublicWorkDefinitionData::MakePreset(EDAPublicWorkKind::Bridge, Id, PwRegion);
		Def.StartingIntegrity = Integrity;
		Def.DecayPercentPerWorldDay = 0.f;
		Def.FloodChancePerWorldDay = 0.f;
		Def.bVillageFunds = false;
		return Def;
	}

	FDAPublicWorkDonor MakePlayer(const TCHAR* Key, const TCHAR* Guild = TEXT(""))
	{
		FDAPublicWorkDonor Donor;
		Donor.Key = Key;
		Donor.Name = Key;
		Donor.GuildTag = Guild;
		return Donor;
	}

	int32 CountType(const TArray<FDAPublicWorkEvent>& Events, EDAPublicWorkEventType Type)
	{
		int32 Found = 0;
		for (const FDAPublicWorkEvent& Event : Events)
		{
			Found += Event.Type == Type ? 1 : 0;
		}
		return Found;
	}

	/** Gives a whole open round from one player. */
	void PayInFull(FDAPublicWorks& Works, FName WorkId, const FDAPublicWorksRules& Rules, const FDAPublicWorkDonor& Donor)
	{
		const FDAPublicWorkState* State = Works.FindState(WorkId);
		const TArray<FDAPublicWorkLine> Lines = State ? State->Lines : TArray<FDAPublicWorkLine>();
		for (const FDAPublicWorkLine& Line : Lines)
		{
			int32 Taken = 0;
			Works.ContributeItems(WorkId, Donor, Line.ItemId, Line.Remaining(), 0.0, Rules, Taken);
		}
		int64 CoinTaken = 0;
		Works.ContributeCoins(WorkId, Donor, Works.GetCoinsNeeded(WorkId), 0.0, Rules, CoinTaken);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPublicWorksRepairRoundTest, "DA.Livelihoods.PublicWorks.BrokenBridgeIsRepairedOnlyByAFullRound", DALivelihoodTests::Flags)
bool FDAPublicWorksRepairRoundTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksTests;
	const FDAPublicWorksRules Rules;
	FDAPublicWorks Works;
	const FName Id(TEXT("Bridge_A"));
	TestTrue(TEXT("Register the bridge"), Works.RegisterWork(MakeBridge(TEXT("Bridge_A")), Rules));
	TestEqual(TEXT("A ruined bridge starts broken"), Works.GetCondition(Id, Rules), EDAPublicWorkCondition::Broken);
	TestEqual(TEXT("The round asks for the whole bill of planks"), Works.GetItemsNeeded(Id, PwPlank), 40);
	TestEqual(TEXT("And the whole coin"), Works.GetCoinsNeeded(Id), int64(400));
	TestFalse(TEXT("The crossing is closed"), Works.IsCrossingOpen(Id, Rules));

	int32 Taken = 0;
	TArray<FDAPublicWorkEvent> Events;
	TestEqual(TEXT("A first gift is taken"), Works.ContributeItems(Id, MakePlayer(TEXT("P1"), TEXT("OAK")), PwPlank, 10, 1.0, Rules, Taken, &Events), EDAPublicWorksResult::Ok);
	TestEqual(TEXT("All ten planks"), Taken, 10);
	TestEqual(TEXT("Now it is being repaired"), Works.GetCondition(Id, Rules), EDAPublicWorkCondition::Repairing);
	TestEqual(TEXT("Still broken in effect"), Works.GetEffectStrength(Id, Rules), 0.f);

	TestEqual(TEXT("Too many planks"), Works.ContributeItems(Id, MakePlayer(TEXT("P2")), PwPlank, 500, 1.0, Rules, Taken), EDAPublicWorksResult::Ok);
	TestEqual(TEXT("Only what the line still needs is taken"), Taken, 30);
	TestEqual(TEXT("The plank line is covered"), Works.ContributeItems(Id, MakePlayer(TEXT("P2")), PwPlank, 1, 1.0, Rules, Taken), EDAPublicWorksResult::NotNeeded);
	TestEqual(TEXT("An item off the bill"), Works.ContributeItems(Id, MakePlayer(TEXT("P2")), PwGrain, 1, 1.0, Rules, Taken), EDAPublicWorksResult::NotNeeded);
	TestEqual(TEXT("A zero count"), Works.ContributeItems(Id, MakePlayer(TEXT("P2")), PwStone, 0, 1.0, Rules, Taken), EDAPublicWorksResult::InvalidCount);

	PayInFull(Works, Id, Rules, MakePlayer(TEXT("P3")));
	const FDAPublicWorkState* State = Works.FindState(Id);
	TestEqual(TEXT("A full round restores it"), State->Integrity, 100.f);
	TestEqual(TEXT("Working"), Works.GetCondition(Id, Rules), EDAPublicWorkCondition::Working);
	TestTrue(TEXT("The crossing is open"), Works.IsCrossingOpen(Id, Rules));
	TestFalse(TEXT("No round is open"), State->bRoundOpen);
	TestEqual(TEXT("Restored once"), State->TimesRestored, 1);
	int64 CoinTaken = 0;
	TestEqual(TEXT("A standing bridge needs nothing"), Works.ContributeCoins(Id, MakePlayer(TEXT("P1")), 5, 1.0, Rules, CoinTaken), EDAPublicWorksResult::NothingNeeded);

	const FDAPublicWorksTotals& Totals = Works.GetTotals();
	TestEqual(TEXT("Everything given was used up: coin"), Totals.CoinSunk, int64(400));
	TestEqual(TEXT("Everything given was used up: units"), Totals.UnitsSunk, int64(40 + 30 + 6));
	FString Error;
	TestTrue(*FString::Printf(TEXT("Conservation holds (%s)"), *Error), Works.CheckConservation(Error));
	TestTrue(TEXT("The planks' giver tops the honour board, with a guild credit"), State->GuildCredits.Num() == 1 && State->GuildCredits[0].Name == TEXT("OAK"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPublicWorksDamageTest, "DA.Livelihoods.PublicWorks.DamageOpensAProportionalRoundAndSiegesHit", DALivelihoodTests::Flags)
bool FDAPublicWorksDamageTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksTests;
	const FDAPublicWorksRules Rules;
	FDAPublicWorks Works;
	const FName Id(TEXT("Bridge_B"));
	FDAPublicWorkDefinitionData Def = MakeBridge(TEXT("Bridge_B"), 100.f);
	Def.TerritoryId = TEXT("Ashford_Keep");
	Works.RegisterWork(Def, Rules);
	TestFalse(TEXT("A sound bridge has no round"), Works.FindState(Id)->bRoundOpen);

	TArray<FDAPublicWorkEvent> Events;
	TestTrue(TEXT("A raid hits it"), Works.ApplyDamage(Id, 50.f, EDAPublicWorkDamageCause::Raid, 10.0, Rules, &Events));
	TestEqual(TEXT("Half gone: damaged"), Works.GetCondition(Id, Rules), EDAPublicWorkCondition::Damaged);
	TestEqual(TEXT("Damaged still works, weaker"), Works.GetEffectStrength(Id, Rules), Rules.DamagedEffectScale);
	TestEqual(TEXT("The round asks for half the planks"), Works.GetItemsNeeded(Id, PwPlank), 20);
	TestEqual(TEXT("And half the iron"), Works.GetItemsNeeded(Id, PwIron), 3);
	TestEqual(TEXT("It remembers the raid"), Works.FindState(Id)->LastDamageCause, EDAPublicWorkDamageCause::Raid);
	TestEqual(TEXT("One damage event"), CountType(Events, EDAPublicWorkEventType::Damaged), 1);

	TestEqual(TEXT("The siege of its territory hits it"), Works.DamageTerritory(TEXT("Ashford_Keep"), 40.f, EDAPublicWorkDamageCause::Siege, 11.0, Rules), 1);
	TestEqual(TEXT("Down to 10: broken"), Works.GetCondition(Id, Rules), EDAPublicWorkCondition::Broken);
	TestEqual(TEXT("The round grew to match"), Works.GetItemsNeeded(Id, PwPlank), 36);
	TestEqual(TEXT("Another territory's siege does nothing"), Works.DamageTerritory(TEXT("Elsewhere"), 40.f, EDAPublicWorkDamageCause::Siege, 11.0, Rules), 0);
	TestFalse(TEXT("Unknown work"), Works.ApplyDamage(TEXT("Nope"), 10.f, EDAPublicWorkDamageCause::Raid, 0.0, Rules));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPublicWorksWearTest, "DA.Livelihoods.PublicWorks.WearFollowsSeasonsAndFloodsAreSeeded", DALivelihoodTests::Flags)
bool FDAPublicWorksWearTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksTests;
	const FDAPublicWorksRules Rules;
	FDAPublicWorks Works;
	FDAPublicWorkDefinitionData Def = MakeBridge(TEXT("Bridge_C"), 100.f);
	Def.DecayPercentPerWorldDay = 1.f;
	Works.RegisterWork(Def, Rules);

	Works.Step(FDAPublicWorksStepContext(Rules, 0.0, EDASeason::Winter));
	TestEqual(TEXT("The first pass only marks the day"), Works.FindState(TEXT("Bridge_C"))->Integrity, 100.f);
	Works.Step(FDAPublicWorksStepContext(Rules, 24.0 * 10.0, EDASeason::Winter));
	TestEqual(TEXT("Ten winter days at 1.5x"), Works.FindState(TEXT("Bridge_C"))->Integrity, 85.f, 0.01f);
	Works.Step(FDAPublicWorksStepContext(Rules, 24.0 * 10.0 + 5.0, EDASeason::Winter));
	TestEqual(TEXT("No new day, no wear"), Works.FindState(TEXT("Bridge_C"))->Integrity, 85.f, 0.01f);
	Works.Step(FDAPublicWorksStepContext(Rules, 24.0 * 5000.0, EDASeason::Summer));
	TestEqual(TEXT("A long gap catches up only MaxCatchUpWorldDays"), Works.FindState(TEXT("Bridge_C"))->Integrity,
		85.f - static_cast<float>(Rules.MaxCatchUpWorldDays) * 0.75f, 0.05f);

	// Floods: the same work, days and weather always roll the same; a sure flood always hits.
	auto RunFloods = [&Rules](float Chance, EDAWeatherState Weather)
	{
		FDAPublicWorks Ledger;
		FDAPublicWorkDefinitionData Ford = MakeBridge(TEXT("Ford_A"), 100.f);
		Ford.Kind = EDAPublicWorkKind::Ford;
		Ford.FloodChancePerWorldDay = Chance;
		Ford.FloodDamagePercent = 5.f;
		Ledger.RegisterWork(Ford, Rules);
		Ledger.Step(FDAPublicWorksStepContext(Rules, 0.0, EDASeason::Spring));
		FDAPublicWorksStepContext Wet(Rules, 24.0 * 20.0, EDASeason::Spring);
		Wet.WeatherOf = [Weather](FName) { return Weather; };
		TArray<FDAPublicWorkEvent> Events;
		Ledger.Step(Wet, &Events);
		return CountType(Events, EDAPublicWorkEventType::Damaged);
	};
	TestEqual(TEXT("Floods are seeded: same inputs, same floods"), RunFloods(0.2f, EDAWeatherState::Rain), RunFloods(0.2f, EDAWeatherState::Rain));
	TestEqual(TEXT("A sure flood hits every day"), RunFloods(1.f, EDAWeatherState::Clear), 20);
	TestEqual(TEXT("No chance, no floods"), RunFloods(0.f, EDAWeatherState::Storm), 0);
	TestTrue(TEXT("Storms flood more than clear skies over a long run"), RunFloods(0.1f, EDAWeatherState::Storm) >= RunFloods(0.1f, EDAWeatherState::Clear));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPublicWorksVillageTest, "DA.Livelihoods.PublicWorks.VillagersPayTowardRepairsAndKeepTheirReserve", DALivelihoodTests::Flags)
bool FDAPublicWorksVillageTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksTests;
	FPwWorld World;
	FDANpcSimulation Npcs;
	const FDANpcId Rich = World.AddPwVillager(Npcs, TEXT("Smith"), TEXT("Osric Hale"), PwRegion);
	const FDANpcId Poor = World.AddPwVillager(Npcs, TEXT("Farmer"), TEXT("Wat Field"), PwRegion);
	const FDANpcId Away = World.AddPwVillager(Npcs, TEXT("Farmer"), TEXT("Ada Far"), PwOtherRegion);
	FDAPublicWorksRules Rules;
	Rules.VillageCoinPerWorldDay = 30;
	Rules.VillageItemsPerWorldDay = 5;
	Rules.VillageCoinReserve = 50;
	Npcs.GetMutableLivingNpc(Rich)->Coins = 70;
	Npcs.GetMutableLivingNpc(Poor)->Coins = 40;
	Npcs.GetMutableLivingNpc(Away)->Coins = 1000;
	for (const FDANpcId Villager : {Rich, Poor})
	{
		// Only the stone below is on offer: empty every bag of what the bridge's bill asks for.
		FDAInventory* VillagerBag = Npcs.GetMutableInventory(Villager);
		for (const FName Item : {PwPlank, PwStone, PwIron})
		{
			VillagerBag->RemoveItem(Item, VillagerBag->CountItem(Item));
		}
	}
	FDAInventory* RichBag = Npcs.GetMutableInventory(Rich);
	TestEqual(TEXT("The smith has stone to spare"), RichBag->AddItem(World, PwStone, 8), EDAInventoryResult::Success);
	const int64 CoinBefore = Npcs.FindNpc(Rich)->Coins + Npcs.FindNpc(Poor)->Coins + Npcs.FindNpc(Away)->Coins;

	FDAPublicWorks Works;
	FDAPublicWorkDefinitionData Def = MakeBridge(TEXT("Bridge_V"));
	Def.bVillageFunds = true;
	Works.RegisterWork(Def, Rules);
	FDAPublicWorksStepContext Context(Rules, 0.0, EDASeason::Spring);
	Context.Npcs = &Npcs;
	Works.Step(Context);
	FDAPublicWorksStepContext NextDay(Rules, 24.0, EDASeason::Spring);
	NextDay.Npcs = &Npcs;
	Works.Step(NextDay);

	const FDAPublicWorkState* State = Works.FindState(TEXT("Bridge_V"));
	TestEqual(TEXT("The smith gives down to the reserve"), Npcs.FindNpc(Rich)->Coins, int64(50));
	TestEqual(TEXT("The poor farmer gives nothing"), Npcs.FindNpc(Poor)->Coins, int64(40));
	TestEqual(TEXT("Villagers elsewhere give nothing"), Npcs.FindNpc(Away)->Coins, int64(1000));
	TestEqual(TEXT("The work holds the smith's coin"), State->CoinsPledged, int64(20));
	TestEqual(TEXT("Stone, up to the daily goods cap"), State->Lines.FindByPredicate([](const FDAPublicWorkLine& L) { return L.ItemId == PwStone; })->Pledged, 5);
	TestEqual(TEXT("Out of the smith's bag"), Npcs.FindNpc(Rich)->Inventory.CountItem(PwStone), 3);
	const int64 CoinAfter = Npcs.FindNpc(Rich)->Coins + Npcs.FindNpc(Poor)->Coins + Npcs.FindNpc(Away)->Coins;
	TestEqual(TEXT("No coin made or lost"), CoinAfter + State->CoinsPledged, CoinBefore);
	TestEqual(TEXT("Counted as village coin"), Works.GetTotals().CoinFromVillages, int64(20));
	TestTrue(TEXT("The village is on the honour board"), State->Contributors.Num() == 1 && State->Contributors[0].Key.StartsWith(TEXT("village:")));
	FString Error;
	TestTrue(*FString::Printf(TEXT("Conservation holds (%s)"), *Error), Works.CheckConservation(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPublicWorksEffectsTest, "DA.Livelihoods.PublicWorks.MillWellAndTrenchEffects", DALivelihoodTests::Flags)
bool FDAPublicWorksEffectsTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksTests;
	FPwWorld World;
	FDANpcSimulation Npcs;
	const FDANpcId MillHousehold = World.AddPwVillager(Npcs, TEXT("Farmer"), TEXT("Wat Field"), PwRegion);
	FDAInventory* Bag = Npcs.GetMutableInventory(MillHousehold);
	Bag->RemoveItem(PwGrain, Bag->CountItem(PwGrain));
	Bag->RemoveItem(PwBread, Bag->CountItem(PwBread));
	Bag->AddItem(World, PwGrain, 12);
	FDAPublicWorksRules Rules;
	Rules.FouledWellSafetyPerWorldDay = 0.1f;

	FDAPublicWorks Works;
	FDAPublicWorkDefinitionData Mill = FDAPublicWorkDefinitionData::MakePreset(EDAPublicWorkKind::Watermill, TEXT("Mill_A"), PwRegion);
	Mill.StartingIntegrity = 100.f;
	Mill.DecayPercentPerWorldDay = 0.f;
	Mill.FloodChancePerWorldDay = 0.f;
	Mill.bVillageFunds = false;
	FDAPublicWorkPriceEffect Cheaper;
	Cheaper.ItemId = PwBread;
	Cheaper.MultiplierWhenWorking = 0.8f;
	Mill.PriceEffects.Add(Cheaper);
	FDAPublicWorkDefinitionData Well = FDAPublicWorkDefinitionData::MakePreset(EDAPublicWorkKind::Well, TEXT("Well_A"), PwRegion);
	Well.StartingIntegrity = 0.f;
	Well.bVillageFunds = false;
	FDAPublicWorkDefinitionData Trench = FDAPublicWorkDefinitionData::MakePreset(EDAPublicWorkKind::SaltTrench, TEXT("Trench_A"), PwRegion);
	Trench.StartingIntegrity = 100.f;
	Trench.DecayPercentPerWorldDay = 0.f;
	Trench.FloodChancePerWorldDay = 0.f;
	TestTrue(TEXT("Register the mill"), Works.RegisterWork(Mill, Rules));
	TestTrue(TEXT("Register the well"), Works.RegisterWork(Well, Rules));
	TestTrue(TEXT("Register the trench"), Works.RegisterWork(Trench, Rules));

	TestEqual(TEXT("A working mill makes bread cheaper in its region"), Works.GetPriceMultiplier(PwRegion, PwBread, Rules), 0.8f, 0.001f);
	TestEqual(TEXT("Not elsewhere"), Works.GetPriceMultiplier(PwOtherRegion, PwBread, Rules), 1.f, 0.001f);
	TestTrue(TEXT("A broken well fouls the region's water"), Works.IsWaterFouled(PwRegion, Rules));
	TestFalse(TEXT("A region with no well is not fouled"), Works.IsWaterFouled(PwOtherRegion, Rules));
	TestTrue(TEXT("The trench holds the Rootrot back"), Works.IsRootrotHeldBack(PwRegion, Rules));

	const float SafetyBefore = Npcs.FindNpc(MillHousehold)->Needs.Safety;
	FDAPublicWorksStepContext First(Rules, 0.0, EDASeason::Spring);
	First.Npcs = &Npcs;
	First.Catalog = &World;
	Works.Step(First);
	FDAPublicWorksStepContext Later(Rules, 24.0 * 2.0, EDASeason::Spring);
	Later.Npcs = &Npcs;
	Later.Catalog = &World;
	TArray<FDAPublicWorkEvent> Events;
	Works.Step(Later, &Events);
	TestEqual(TEXT("The mill grinds what is over the reserve: two batches"), Npcs.FindNpc(MillHousehold)->Inventory.CountItem(PwBread), 6);
	TestEqual(TEXT("The reserve of grain is kept"), Npcs.FindNpc(MillHousehold)->Inventory.CountItem(PwGrain), 6);
	TestEqual(TEXT("Fouled water unsettles the villagers, a day at a time"), Npcs.FindNpc(MillHousehold)->Needs.Safety,
		FMath::Max(0.f, SafetyBefore - 0.2f), 0.001f);

	Works.ApplyDamage(TEXT("Mill_A"), 100.f, EDAPublicWorkDamageCause::Flood, 50.0, Rules);
	Works.ApplyDamage(TEXT("Trench_A"), 100.f, EDAPublicWorkDamageCause::Flood, 50.0, Rules);
	TestEqual(TEXT("A broken mill gives no discount"), Works.GetPriceMultiplier(PwRegion, PwBread, Rules), 1.f, 0.001f);
	TestFalse(TEXT("A washed-out trench holds nothing back"), Works.IsRootrotHeldBack(PwRegion, Rules));
	PayInFull(Works, TEXT("Well_A"), Rules, MakePlayer(TEXT("P1")));
	TestFalse(TEXT("A mended well cleans the water"), Works.IsWaterFouled(PwRegion, Rules));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPublicWorksSaveTest, "DA.Livelihoods.PublicWorks.SaveRoundTripsAndRefusesDamage", DALivelihoodTests::Flags)
bool FDAPublicWorksSaveTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksTests;
	const FDAPublicWorksRules Rules;
	FDAPublicWorks Works;
	Works.RegisterWork(MakeBridge(TEXT("Bridge_S")), Rules);
	Works.RegisterWork(MakeBridge(TEXT("Bridge_T"), 100.f), Rules);
	int32 Taken = 0;
	Works.ContributeItems(TEXT("Bridge_S"), MakePlayer(TEXT("P1"), TEXT("OAK")), PwPlank, 12, 0.0, Rules, Taken);
	PayInFull(Works, TEXT("Bridge_T"), Rules, MakePlayer(TEXT("P2"))); // Nothing needed: a no-op.
	Works.ApplyDamage(TEXT("Bridge_T"), 30.f, EDAPublicWorkDamageCause::Raid, 5.0, Rules);
	PayInFull(Works, TEXT("Bridge_T"), Rules, MakePlayer(TEXT("P2")));
	Works.SetLastRegionDay(7);

	TArray<uint8> Bytes;
	DAPublicWorksPersistence::Write(Works.GetSortedStates(), Works.GetTotals(), Works.GetLastRegionDay(), Bytes);
	TArray<FDAPublicWorkState> Loaded;
	FDAPublicWorksTotals LoadedTotals;
	int64 RegionDay = 0;
	FString Error;
	TestTrue(*FString::Printf(TEXT("Reads back (%s)"), *Error), DAPublicWorksPersistence::Read(DAPublicWorksPersistence::SectionVersion, Bytes, Loaded, LoadedTotals, RegionDay, Error));
	TestEqual(TEXT("Two works"), Loaded.Num(), 2);
	TestEqual(TEXT("Region day"), RegionDay, int64(7));
	TestEqual(TEXT("Totals"), LoadedTotals.UnitsIn, Works.GetTotals().UnitsIn);

	// A new server: the sites register first, then the save loads over them.
	FDAPublicWorks Fresh;
	Fresh.RegisterWork(MakeBridge(TEXT("Bridge_S")), Rules);
	Fresh.RegisterWork(MakeBridge(TEXT("Bridge_T"), 100.f), Rules);
	Fresh.RestoreSaved(MoveTemp(Loaded), LoadedTotals, Rules);
	TestEqual(TEXT("The planks given are still pledged"), Fresh.GetItemsNeeded(TEXT("Bridge_S"), PwPlank), 28);
	TestEqual(TEXT("The mended bridge is still mended"), Fresh.FindState(TEXT("Bridge_T"))->TimesRestored, 1);
	TestEqual(TEXT("Honour boards survive"), Fresh.FindState(TEXT("Bridge_S"))->GuildCredits.Num(), 1);
	TestTrue(*FString::Printf(TEXT("Conservation holds after a load (%s)"), *Error), Fresh.CheckConservation(Error));

	TArray<uint8> Damaged = Bytes;
	Damaged.Add(0);
	TestFalse(TEXT("Trailing bytes are refused"), DAPublicWorksPersistence::Read(DAPublicWorksPersistence::SectionVersion, Damaged, Loaded, LoadedTotals, RegionDay, Error));
	TestFalse(TEXT("A newer version is refused"), DAPublicWorksPersistence::Read(DAPublicWorksPersistence::SectionVersion + 1, Bytes, Loaded, LoadedTotals, RegionDay, Error));
	FDAPublicWorksTotals Wrong = Works.GetTotals();
	Wrong.CoinIn += 5;
	TArray<uint8> BadTotals;
	DAPublicWorksPersistence::Write(Works.GetSortedStates(), Wrong, 0, BadTotals);
	TestFalse(TEXT("Totals that do not add up are refused"), DAPublicWorksPersistence::Read(DAPublicWorksPersistence::SectionVersion, BadTotals, Loaded, LoadedTotals, RegionDay, Error));
	TArray<FDAPublicWorkState> Overpaid = Works.GetSortedStates();
	Overpaid[0].Lines[0].Pledged = Overpaid[0].Lines[0].Needed + 1;
	TArray<uint8> BadLine;
	DAPublicWorksPersistence::Write(Overpaid, Works.GetTotals(), 0, BadLine);
	TestFalse(TEXT("A line pledged past its need is refused"), DAPublicWorksPersistence::Read(DAPublicWorksPersistence::SectionVersion, BadLine, Loaded, LoadedTotals, RegionDay, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPublicWorksPresetTest, "DA.Livelihoods.PublicWorks.EveryPresetIsValidAndUsesRealItems", DALivelihoodTests::Flags)
bool FDAPublicWorksPresetTest::RunTest(const FString& Parameters)
{
	using namespace DAPublicWorksTests;
	const DALivelihoodTests::FPresetCatalog Catalog;
	const EDAPublicWorkKind Kinds[] = {EDAPublicWorkKind::Bridge, EDAPublicWorkKind::Ford, EDAPublicWorkKind::Watermill, EDAPublicWorkKind::Well,
		EDAPublicWorkKind::SaltTrench, EDAPublicWorkKind::Other};
	for (const EDAPublicWorkKind Kind : Kinds)
	{
		const FDAPublicWorkDefinitionData Def = FDAPublicWorkDefinitionData::MakePreset(Kind, TEXT("Preset"), PwRegion);
		FString Error;
		TestTrue(*FString::Printf(TEXT("Preset %d validates (%s)"), static_cast<int32>(Kind), *Error), Def.Validate(Error));
		for (const FDAItemAmount& Line : Def.RepairBill)
		{
			TestNotNull(*FString::Printf(TEXT("Bill item %s exists"), *Line.GetItemId().ToString()), Catalog.FindItemDefinition(Line.GetItemId()));
		}
		if (Def.Conversion.IsEnabled())
		{
			TestNotNull(TEXT("Conversion input exists"), Catalog.FindItemDefinition(Def.Conversion.InputItem));
			TestNotNull(TEXT("Conversion output exists"), Catalog.FindItemDefinition(Def.Conversion.OutputItem));
		}
	}
	FDAPublicWorkDefinitionData Empty;
	Empty.WorkId = TEXT("Blank_Well");
	Empty.Kind = EDAPublicWorkKind::Well;
	Empty.FillFromPresetIfEmpty();
	TestTrue(TEXT("A blank site takes its kind's bill"), Empty.HasRepairBill());
	FString RulesError;
	TestTrue(TEXT("Default rules validate"), FDAPublicWorksRules().Validate(RulesError));
	(void)PwSalt;
	return true;
}

#endif
