// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The town ledger: founding once, the daily count, averages, moods, the census of live records and the save section.
// Run: Automation RunTests DA.Livelihoods.Towns

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcArchetype.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulation.h"
#include "Farming/DAFarmSimulation.h"
#include "Misc/AutomationTest.h"
#include "Tests/DALivelihoodTestCatalog.h"
#include "Towns/DATownCensusTaker.h"
#include "Towns/DATownLedger.h"
#include "Towns/DATownPersistence.h"

namespace DATownTests
{
	const FName Mill(TEXT("Region_Mill"));
	const FName Ford(TEXT("Region_Ford"));
	const FName Faction(TEXT("Faction_EmberCrown"));

	/** People who eat 1 Hunger a day, FoodDays of food each, the first NumStarving of them starving. */
	FDATownCensus MakeCensus(int32 People, double FoodDays, int32 NumStarving = 0)
	{
		FDATownCensus Census;
		for (int32 Index = 0; Index < People; ++Index)
		{
			FDATownResident Resident;
			Resident.Role = Index % 2 ? FName(TEXT("Farmer")) : FName(TEXT("Labourer"));
			Resident.FoodPerDay = 1.0;
			Resident.FoodHeld = FoodDays;
			Resident.bStarving = Index < NumStarving;
			Resident.Coins = 10;
			Census.AddResident(Resident);
		}
		return Census;
	}

	FDATownLedger MakeLedger()
	{
		FDATownLedger Ledger;
		Ledger.Register(Mill, Faction, FDATownLand());
		return Ledger;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATownFoundingTest, "DA.Livelihoods.Towns.Founding", DALivelihoodTests::Flags)

bool FDATownFoundingTest::RunTest(const FString& Parameters)
{
	using namespace DATownTests;
	const FDATownRules Rules;
	FDATownLedger Ledger = MakeLedger();
	TestFalse(TEXT("A town needs a region"), Ledger.Register(NAME_None, Faction, FDATownLand()));
	TestFalse(TEXT("New town is not founded"), Ledger.IsFounded(Mill));
	TestFalse(TEXT("Nobody founds nothing"), Ledger.MarkFounded(Mill, 0));
	TestFalse(TEXT("An unknown town cannot be founded"), Ledger.MarkFounded(Ford, 5));
	TestTrue(TEXT("Founded"), Ledger.MarkFounded(Mill, 12));

	Ledger.ApplyCount(Mill, 3, 0.0, MakeCensus(12, 5.0), Rules);
	Ledger.ApplyCount(Mill, 4, 0.0, FDATownCensus(), Rules);
	Ledger.ApplyCount(Mill, 5, 0.0, FDATownCensus(), Rules);
	const FDATownState* Town = Ledger.Find(Mill);
	if (!TestNotNull(TEXT("Town"), Town))
	{
		return false;
	}
	TestTrue(TEXT("An emptied town still counts as founded"), Town->bFounded);
	TestTrue(TEXT("Mood is empty"), Town->Mood == EDATownMood::Empty);
	TestEqual(TEXT("Empty since the first empty count"), Town->EmptySinceDay, static_cast<int64>(4));

	FDATownLand Better;
	Better.Fertility = 0.9f;
	TestTrue(TEXT("Registers again"), Ledger.Register(Mill, Faction, Better));
	TestTrue(TEXT("Registering again keeps the history"), Ledger.IsFounded(Mill) && Ledger.Find(Mill)->DaysCounted == 3);
	TestEqual(TEXT("and takes the new land"), Ledger.Find(Mill)->Land.Fertility, 0.9f);

	TestTrue(TEXT("Settled again"), Ledger.MarkFounded(Mill, 7));
	TestEqual(TEXT("Fresh history"), Ledger.Find(Mill)->DaysCounted, 0);
	TestEqual(TEXT("New founders"), Ledger.Find(Mill)->FoundedPeople, 7);
	TestEqual(TEXT("No longer empty"), Ledger.Find(Mill)->EmptySinceDay, static_cast<int64>(-1));
	TestEqual(TEXT("Land kept"), Ledger.Find(Mill)->Land.Fertility, 0.9f);

	// A world saved before the ledger: people are there, nobody ever told it they were founded.
	Ledger.Register(Ford, Faction, FDATownLand());
	FDATownCensus Old = MakeCensus(9, 5.0);
	Old.Deaths = 2;
	Ledger.ApplyCount(Ford, 1, 0.0, Old, Rules);
	TestTrue(TEXT("Counting people founds the town"), Ledger.IsFounded(Ford));
	TestEqual(TEXT("with the dead among the founders"), Ledger.Find(Ford)->FoundedPeople, 11);
	TestTrue(TEXT("Towns stay in name order"), Ledger.GetTowns()[0].Region == Ford && Ledger.GetTowns()[1].Region == Mill);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATownCountTest, "DA.Livelihoods.Towns.DailyCount", DALivelihoodTests::Flags)

bool FDATownCountTest::RunTest(const FString& Parameters)
{
	using namespace DATownTests;
	constexpr double Hour = 3600.0;
	TestEqual(TEXT("Morning belongs to yesterday's count"), FDATownLedger::CountDayAt(11.9 * Hour, 12.f), static_cast<int64>(-1));
	TestEqual(TEXT("Noon starts the day's count"), FDATownLedger::CountDayAt(12.0 * Hour, 12.f), static_cast<int64>(0));
	TestEqual(TEXT("and it lasts to the next noon"), FDATownLedger::CountDayAt(35.9 * Hour, 12.f), static_cast<int64>(0));
	TestEqual(TEXT("Next noon"), FDATownLedger::CountDayAt(36.0 * Hour, 12.f), static_cast<int64>(1));

	FDATownRules Rules;
	Rules.AverageDays = 4;
	FDATownLedger Ledger = MakeLedger();
	const FDATownCensus Fed = MakeCensus(10, 8.0);
	TestEqual(TEXT("Food days"), Fed.FoodDays(), 8.0);
	TestEqual(TEXT("Roles counted"), Fed.CountRole(TEXT("Farmer")), 5);
	TestEqual(TEXT("Coin counted"), Fed.Coins, static_cast<int64>(100));

	TestFalse(TEXT("No count before the first noon"), Ledger.ApplyCount(Mill, -1, 0.0, Fed, Rules));
	TestTrue(TEXT("Counted"), Ledger.ApplyCount(Mill, 0, 0.0, Fed, Rules));
	TestEqual(TEXT("First day is the average"), Ledger.Find(Mill)->Averages.FoodDays, 8.0);
	TestFalse(TEXT("The same day is not counted twice"), Ledger.ApplyCount(Mill, 0, 0.0, MakeCensus(10, 0.0), Rules));
	Ledger.ApplyCount(Mill, 1, 0.0, MakeCensus(10, 4.0), Rules);
	TestTrue(TEXT("Second day: plain average"), FMath::IsNearlyEqual(Ledger.Find(Mill)->Averages.FoodDays, 6.0, 1e-9));
	Ledger.ApplyCount(Mill, 5, 0.0, MakeCensus(10, 6.0), Rules);
	TestEqual(TEXT("Missed days are not made up"), Ledger.Find(Mill)->DaysCounted, 3);
	for (int64 Day = 6; Day < 60; ++Day)
	{
		Ledger.ApplyCount(Mill, Day, 0.0, MakeCensus(10, 2.0), Rules);
	}
	TestTrue(TEXT("Old days fade"), FMath::IsNearlyEqual(Ledger.Find(Mill)->Averages.FoodDays, 2.0, 1e-3));
	TestTrue(TEXT("A clock set back does not stop the counts"), Ledger.ApplyCount(Mill, 10, 0.0, Fed, Rules));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATownMoodTest, "DA.Livelihoods.Towns.Mood", DALivelihoodTests::Flags)

bool FDATownMoodTest::RunTest(const FString& Parameters)
{
	using namespace DATownTests;
	const FDATownRules Rules;
	auto MoodOf = [&Rules](const FDATownCensus& Census)
	{
		FDATownLedger Ledger = MakeLedger();
		Ledger.ApplyCount(Mill, 1, 0.0, Census, Rules);
		return Ledger.Find(Mill)->Mood;
	};
	TestTrue(TEXT("Plenty: thriving"), MoodOf(MakeCensus(20, 20.0)) == EDATownMood::Thriving);
	TestTrue(TEXT("Enough: steady"), MoodOf(MakeCensus(20, 6.0)) == EDATownMood::Steady);
	TestTrue(TEXT("Little food: strained"), MoodOf(MakeCensus(20, 1.0)) == EDATownMood::Strained);
	TestTrue(TEXT("Some starving beside full larders: strained"), MoodOf(MakeCensus(20, 20.0, 4)) == EDATownMood::Strained);
	TestTrue(TEXT("Half starving: failing"), MoodOf(MakeCensus(20, 1.0, 10)) == EDATownMood::Failing);
	FDATownCensus Raided = MakeCensus(10, 20.0);
	Raided.Deaths = Raided.Killed = 10;
	TestTrue(TEXT("Half killed: failing"), MoodOf(Raided) == EDATownMood::Failing);
	FDATownCensus WipedOut;
	WipedOut.Deaths = WipedOut.Killed = 10;
	TestTrue(TEXT("Everyone killed: empty"), MoodOf(WipedOut) == EDATownMood::Empty);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATownSaveTest, "DA.Livelihoods.Towns.Saving", DALivelihoodTests::Flags)

bool FDATownSaveTest::RunTest(const FString& Parameters)
{
	using namespace DATownTests;
	const FDATownRules Rules;
	FDATownLedger Ledger = MakeLedger();
	Ledger.Register(Ford, TEXT("Faction_Wyrdkin"), FDATownLand());
	Ledger.MarkFounded(Mill, 12);
	Ledger.ApplyCount(Mill, 1, 1234.5678, MakeCensus(12, 7.3, 1), Rules);
	Ledger.ApplyCount(Mill, 2, 90000.1, MakeCensus(11, 6.1), Rules);

	Ledger.SetStore(Mill, {{FName(TEXT("Item_Stone")), 12}, {FName(TEXT("Item_Log")), 7}, {FName(TEXT("Item_Plank")), 0}});

	TArray<uint8> Data;
	DATownPersistence::Write(Ledger.GetTowns(), Data);
	TArray<FDATownState> Loaded;
	FString Error;
	if (!TestTrue(TEXT("Reads back"), DATownPersistence::Read(DATownPersistence::SectionVersion, Data, Loaded, Error)))
	{
		AddError(Error);
		return false;
	}

	// The settlement registers first, then the save arrives.
	FDATownLedger After;
	FDATownLand Land;
	Land.FieldRoom = 77;
	After.Register(Mill, Faction, Land);
	After.RestoreSaved(MoveTemp(Loaded));
	const FDATownState* Before = Ledger.Find(Mill);
	const FDATownState* Town = After.Find(Mill);
	if (!TestNotNull(TEXT("Town restored"), Town))
	{
		return false;
	}
	TestTrue(TEXT("Founded kept"), Town->bFounded && Town->FoundedPeople == 12);
	TestTrue(TEXT("Averages exact"), Town->Averages == Before->Averages);
	TestTrue(TEXT("Count day, time and mood kept"),
		Town->LastCountDay == 2 && Town->LastCountSimSeconds == Before->LastCountSimSeconds && Town->DaysCounted == 2 && Town->Mood == Before->Mood);
	TestEqual(TEXT("Land comes from the settlement"), Town->Land.FieldRoom, 77);
	TestTrue(TEXT("The store comes back, without empty lines"),
		Town->Store.Num() == 2 && Town->Store.FindRef(TEXT("Item_Stone")) == 12 && Town->Store.FindRef(TEXT("Item_Log")) == 7);
	TestTrue(TEXT("A town with no settlement yet is kept"), After.Find(Ford) != nullptr);

	TArray<FDATownState> Untouched;
	TestFalse(TEXT("Unknown version refused"), DATownPersistence::Read(99, Data, Untouched, Error));
	for (int32 Length = 0; Length < Data.Num(); ++Length)
	{
		TArray<uint8> Cut(Data.GetData(), Length);
		if (DATownPersistence::Read(DATownPersistence::SectionVersion, Cut, Untouched, Error))
		{
			AddError(FString::Printf(TEXT("A section cut to %d bytes was accepted"), Length));
		}
	}

	// One town as version 1 wrote it: the same bytes without the number of items at the end.
	FDATownLedger Single;
	Single.Register(Mill, Faction, FDATownLand());
	Single.MarkFounded(Mill, 5);
	TArray<uint8> Old;
	DATownPersistence::Write(Single.GetTowns(), Old);
	Old.SetNum(Old.Num() - 4);
	TArray<FDATownState> FromOld;
	TestTrue(TEXT("A save from before stores still loads"),
		DATownPersistence::Read(1, Old, FromOld, Error) && FromOld.Num() == 1 && FromOld[0].FoundedPeople == 5 && FromOld[0].Store.IsEmpty());

	TArray<uint8> Longer = Data;
	Longer.Add(0);
	TestFalse(TEXT("Extra bytes refused"), DATownPersistence::Read(DATownPersistence::SectionVersion, Longer, Untouched, Error));
	TArray<FDATownState> Twice = Ledger.GetTowns();
	Twice.Append(Ledger.GetTowns());
	DATownPersistence::Write(Twice, Longer);
	TestFalse(TEXT("A town listed twice is refused"), DATownPersistence::Read(DATownPersistence::SectionVersion, Longer, Untouched, Error));
	TestTrue(TEXT("Nothing applied from bad sections"), Untouched.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDATownCensusTest, "DA.Livelihoods.Towns.Census", DALivelihoodTests::Flags)

bool FDATownCensusTest::RunTest(const FString& Parameters)
{
	using namespace DATownTests;

	class FPresets : public DALivelihoodTests::FPresetCatalog, public FDANpcArchetypeSource
	{
	public:
		FPresets()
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
	} World;

	FDANpcSimulation Npcs;
	const FDANpcSimContext Context(World, World, 4.0);
	auto Add = [&](const TCHAR* Role, FName HomeRegion)
	{
		FDANpcSpawnParams Params;
		Params.ArchetypeId = DANpcArchetypePresets::MakeId(Faction, Role);
		Params.HomeRegion = HomeRegion;
		return Npcs.AddNpc(Context, Params);
	};
	Add(TEXT("Farmer"), Mill);
	Add(TEXT("Farmer"), Mill);
	const FDANpcId Doomed = Add(TEXT("Labourer"), Mill);
	Add(TEXT("Cook"), Ford);

	const FDATownRules Rules;
	auto Since = [](FName) { return -1.0; };
	const TMap<FName, FDATownCensus> Before = FDATownCensusTaker::CountAll(Npcs, World, nullptr, Since, Rules);
	TestEqual(TEXT("Two regions"), Before.Num(), 2);
	TestEqual(TEXT("Three at the mill"), Before.FindRef(Mill).People, 3);
	TestEqual(TEXT("two of them farmers"), Before.FindRef(Mill).CountRole(TEXT("Farmer")), 2);
	TestEqual(TEXT("One at the ford"), Before.FindRef(Ford).People, 1);
	TestTrue(TEXT("Everyone eats"), Before.FindRef(Mill).FoodPerDay > 0.0);

	int64 Coins = 0;
	double Food = 0.0;
	for (const FDANpcRecord& Npc : Npcs.GetNpcs())
	{
		if (Npc.HomeRegion != Mill)
		{
			continue;
		}
		Coins += Npc.Coins;
		for (const FDANpcConsumable& Eaten : World.FindArchetype(Npc.ArchetypeId)->Consumables)
		{
			Food += Eaten.Need == EDANeed::Hunger ? static_cast<double>(Npc.Inventory.CountItem(Eaten.GetItemId())) * Eaten.Restore : 0.0;
		}
	}
	TestEqual(TEXT("Coin is what is in their purses"), Before.FindRef(Mill).Coins, Coins);
	TestTrue(TEXT("Food is what is in their packs"), FMath::IsNearlyEqual(Before.FindRef(Mill).FoodHeld, Food, 1e-6));

	Npcs.KillNpc(Doomed, EDANpcDeathCause::Killed);
	const FDATownCensus After = FDATownCensusTaker::CountAll(Npcs, World, nullptr, Since, Rules).FindRef(Mill);
	TestEqual(TEXT("The dead are not counted among the living"), After.People, 2);
	TestTrue(TEXT("but as a killing"), After.Deaths == 1 && After.Killed == 1);
	auto Later = [&Npcs](FName) { return Npcs.GetSimTimeSeconds(); };
	TestEqual(TEXT("A death already counted is not counted again"), FDATownCensusTaker::CountAll(Npcs, World, nullptr, Later, Rules).FindRef(Mill).Deaths, 0);

	FDAFarmSimulation Farms;
	FDAFarmPlot Plot;
	Plot.Key = TEXT("Region_Mill_Field00");
	Plot.Region = Mill;
	Plot.CropId = TEXT("Crop_Wheat");
	Farms.AddPlot(Plot);
	TestEqual(TEXT("Fields counted"), FDATownCensusTaker::CountAll(Npcs, World, &Farms, Since, Rules).FindRef(Mill).Fields, 1);
	return true;
}

#endif
