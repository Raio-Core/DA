// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for exploring: finding, studying, riddles, collections, what a player may see, saving, and the shipped
// places. Run: Automation RunTests DA.Exploration

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Discovery/DADiscoveryLogic.h"
#include "Discovery/DADiscoveryPersistence.h"
#include "Items/DAItemDataImport.h"

namespace DADiscoveryTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName Hill(TEXT("Hill"));
	const FName Stone(TEXT("Stone"));
	const FName Grave(TEXT("Grave"));
	const FName Hoard(TEXT("Hoard"));
	const FName Silver(TEXT("Silver"));
	const FName SetA(TEXT("SetA"));
	const FName SetB(TEXT("SetB"));

	FDADiscoveryPlace MakePlace(FName Id, FName SetId, double X)
	{
		FDADiscoveryPlace Place;
		Place.Id = Id;
		Place.Name = Id.ToString();
		Place.Set = SetId;
		Place.X = X;
		Place.FindMetres = 50.f;
		return Place;
	}

	FDADiscoveryFind MakeFind(FName Item, int32 Count)
	{
		FDADiscoveryFind Find;
		Find.Item = Item;
		Find.Count = Count;
		return Find;
	}

	/**
	 * Hill (a lookout with 500 m of view) and Stone (412 m away) are SetA, which leads to Hoard.
	 * Grave can be stumbled on. Hoard needs its riddle and a spade.
	 */
	FDADiscoveryFile MakeFile()
	{
		FDADiscoveryFile File;
		FDADiscoverySet A;
		A.Id = SetA;
		A.Rewards = {MakeFind(Silver, 3)};
		A.Leads = {Hoard};
		FDADiscoverySet B;
		B.Id = SetB;
		File.Sets = {A, B};

		FDADiscoveryPlace HillPlace = MakePlace(Hill, SetA, 0.0);
		HillPlace.RevealMetres = 500.f;
		FDADiscoveryPlace StonePlace = MakePlace(Stone, SetA, 41234.0);
		StonePlace.Finds = {MakeFind(Silver, 2)};
		StonePlace.Leads = {Grave};
		FDADiscoveryPlace GravePlace = MakePlace(Grave, SetB, 30000.0);
		GravePlace.bHidden = true;
		GravePlace.Riddle = TEXT("North of the stone.");
		FDADiscoveryPlace HoardPlace = MakePlace(Hoard, SetB, 20000.0);
		HoardPlace.bHidden = true;
		HoardPlace.bNeedsLead = true;
		HoardPlace.bDig = true;
		HoardPlace.Riddle = TEXT("Under the hill.");
		File.Places = {HillPlace, StonePlace, GravePlace, HoardPlace};
		return File;
	}

	FDADiscoveryCatalog MakeCatalog(FAutomationTestBase& Test)
	{
		FDADiscoveryCatalog Catalog;
		FString Error;
		Test.TestTrue(TEXT("The test places are valid"), FDADiscoveryCatalog::Build(MakeFile(), Catalog, Error));
		return Catalog;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADiscoveryFindTest, "DA.Exploration.Find", DADiscoveryTests::TestFlags)
bool FDADiscoveryFindTest::RunTest(const FString& Parameters)
{
	using namespace DADiscoveryTests;
	const FDADiscoveryCatalog Catalog = MakeCatalog(*this);
	FDADiscoveryRecord Record;
	TestEqual(TEXT("Nothing 60 m away"), FDADiscoveryLogic::FindInReach(Catalog, Record, FVector(6000.0, 0.0, 0.0)).Num(), 0);
	const TArray<FName> AtHill = FDADiscoveryLogic::FindInReach(Catalog, Record, FVector(3000.0, 3000.0, 90000.0));
	TestTrue(TEXT("Height does not count, distance on the flat does"), AtHill.Num() == 1 && AtHill[0] == Hill);
	Record.Add(Hill, DADiscoveryState::Found);
	TestEqual(TEXT("Found once"), FDADiscoveryLogic::FindInReach(Catalog, Record, FVector::ZeroVector).Num(), 0);

	TestEqual(TEXT("A hidden place can be stumbled on"), FDADiscoveryLogic::FindInReach(Catalog, Record, FVector(30000.0, 0.0, 0.0)).Num(), 1);
	const FVector AtHoard(20000.0, 0.0, 0.0);
	TestEqual(TEXT("One that needs its riddle can't"), FDADiscoveryLogic::FindInReach(Catalog, Record, AtHoard).Num(), 0);
	TestTrue(TEXT("Nor is anyone told they are close"), FDADiscoveryLogic::NearestLead(Catalog, Record, AtHoard, 100.f).IsNone());
	Record.Add(Hoard, DADiscoveryState::Lead);
	TestEqual(TEXT("With the riddle it can"), FDADiscoveryLogic::FindInReach(Catalog, Record, AtHoard).Num(), 1);
	TestTrue(TEXT("Close at 90 m"), FDADiscoveryLogic::NearestLead(Catalog, Record, FVector(11000.0, 0.0, 0.0), 100.f) == Hoard);
	TestTrue(TEXT("Not at 110 m"), FDADiscoveryLogic::NearestLead(Catalog, Record, FVector(9000.0, 0.0, 0.0), 100.f).IsNone());
	Record.Add(Hoard, DADiscoveryState::Found);
	TestTrue(TEXT("Not once found"), FDADiscoveryLogic::NearestLead(Catalog, Record, AtHoard, 100.f).IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADiscoveryStudyTest, "DA.Exploration.Study", DADiscoveryTests::TestFlags)
bool FDADiscoveryStudyTest::RunTest(const FString& Parameters)
{
	using namespace DADiscoveryTests;
	const FDADiscoveryCatalog Catalog = MakeCatalog(*this);
	const FDADiscoveryRecord Empty;

	TestTrue(TEXT("Unknown place"), FDADiscoveryLogic::Study(Catalog, Empty, TEXT("Nowhere"), true).Result == EDAStudyResult::UnknownPlace);
	TestTrue(TEXT("Needs its riddle"), FDADiscoveryLogic::Study(Catalog, Empty, Hoard, true).Result == EDAStudyResult::NeedsLead);

	const FDAStudyOutcome AtHill = FDADiscoveryLogic::Study(Catalog, Empty, Hill, false);
	TestTrue(TEXT("Hill studied"), AtHill.Result == EDAStudyResult::Ok && AtHill.Record.Has(Hill, DADiscoveryState::Studied));
	TestTrue(TEXT("The lookout pins the open place in view and no hidden one"), AtHill.NewPins.Num() == 1 && AtHill.NewPins[0] == Stone);
	TestTrue(TEXT("Nothing given, collection not done"), AtHill.Items.IsEmpty() && AtHill.DoneSets.IsEmpty());
	TestTrue(TEXT("The record passed in is untouched"), Empty.States.IsEmpty());
	TestTrue(TEXT("Only once"), FDADiscoveryLogic::Study(Catalog, AtHill.Record, Hill, false).Result == EDAStudyResult::AlreadyStudied);

	const FDAStudyOutcome AtStone = FDADiscoveryLogic::Study(Catalog, AtHill.Record, Stone, false);
	TestTrue(TEXT("Stone finishes the collection"), AtStone.DoneSets.Num() == 1 && AtStone.DoneSets[0] == SetA);
	TestTrue(TEXT("Finds and keepsakes come together, one entry an item"), AtStone.Items.Num() == 1 && AtStone.Items[0].Item == Silver && AtStone.Items[0].Count == 5);
	TestTrue(TEXT("Both riddles learned"), AtStone.NewLeads.Num() == 2 && AtStone.Record.Has(Grave, DADiscoveryState::Lead) && AtStone.Record.Has(Hoard, DADiscoveryState::Lead));

	TestTrue(TEXT("Digging needs a tool"), FDADiscoveryLogic::Study(Catalog, AtStone.Record, Hoard, false).Result == EDAStudyResult::NeedsTool);
	TestTrue(TEXT("And works with one"), FDADiscoveryLogic::Study(Catalog, AtStone.Record, Hoard, true).Result == EDAStudyResult::Ok);

	// A later version adds a place to a collection already paid for.
	FDADiscoveryRecord Older = AtStone.Record;
	Older.States.Remove(Stone);
	const FDAStudyOutcome Again = FDADiscoveryLogic::Study(Catalog, Older, Stone, false);
	TestTrue(TEXT("A collection pays once"), Again.DoneSets.IsEmpty() && Again.Items.Num() == 1 && Again.Items[0].Count == 2);

	int32 Total = 0;
	TestEqual(TEXT("Studied in SetA"), FDADiscoveryLogic::CountStudied(Catalog, AtStone.Record, SetA, Total), 2);
	TestEqual(TEXT("Out of"), Total, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADiscoveryViewTest, "DA.Exploration.View", DADiscoveryTests::TestFlags)
bool FDADiscoveryViewTest::RunTest(const FString& Parameters)
{
	using namespace DADiscoveryTests;
	const FDADiscoveryCatalog Catalog = MakeCatalog(*this);
	TMap<FName, FString> Firsts;
	Firsts.Add(Hill, TEXT("Edda"));
	Firsts.Add(Stone, TEXT("Osric"));
	FDADiscoveryRecord Record;
	TestEqual(TEXT("Nothing known, nothing sent"), FDADiscoveryLogic::MakeView(Catalog, Record, Firsts).Num(), 0);

	Record.Add(Hill, DADiscoveryState::Found);
	Record.Add(Stone, DADiscoveryState::Hinted);
	Record.Add(Hoard, DADiscoveryState::Lead);
	const TArray<FDADiscoveryEntry> View = FDADiscoveryLogic::MakeView(Catalog, Record, Firsts);
	if (!TestEqual(TEXT("Three known"), View.Num(), 3))
	{
		return false;
	}
	TestTrue(TEXT("Found: first finder is told"), View[0].Id == Hill && View[0].FirstFinder == TEXT("Edda"));
	TestTrue(TEXT("Seen: rounded to 100 m, no first finder"), View[1].Location.Equals(FVector(40000.0, 0.0, 0.0)) && View[1].FirstFinder.IsEmpty() && View[1].HasPin());
	TestTrue(TEXT("Riddle: no position at all"), View[2].Id == Hoard && View[2].Location.IsZero() && !View[2].HasPin());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADiscoveryCatalogTest, "DA.Exploration.Catalog", DADiscoveryTests::TestFlags)
bool FDADiscoveryCatalogTest::RunTest(const FString& Parameters)
{
	using namespace DADiscoveryTests;
	FDADiscoveryCatalog Out;
	FString Error;

	FDADiscoveryFile Twice = MakeFile();
	Twice.Places[1].Id = Hill;
	TestFalse(TEXT("Repeated place"), FDADiscoveryCatalog::Build(MoveTemp(Twice), Out, Error));
	FDADiscoveryFile BadSet = MakeFile();
	BadSet.Places[0].Set = TEXT("Nope");
	TestFalse(TEXT("Unknown collection"), FDADiscoveryCatalog::Build(MoveTemp(BadSet), Out, Error));
	FDADiscoveryFile BadLead = MakeFile();
	BadLead.Places[1].Leads = {FName(TEXT("Nope"))};
	TestFalse(TEXT("Lead to nowhere"), FDADiscoveryCatalog::Build(MoveTemp(BadLead), Out, Error));
	FDADiscoveryFile Locked = MakeFile();
	Locked.Sets[0].Leads.Reset();
	TestFalse(TEXT("A riddle nobody teaches"), FDADiscoveryCatalog::Build(MoveTemp(Locked), Out, Error));
	FDADiscoveryFile BadFind = MakeFile();
	BadFind.Places[1].Finds[0].Count = 0;
	TestFalse(TEXT("A find of nothing"), FDADiscoveryCatalog::Build(MoveTemp(BadFind), Out, Error));
	TestTrue(TEXT("Failure leaves nothing behind"), Out.GetPlaces().IsEmpty() && Out.GetSets().IsEmpty());

	TestTrue(TEXT("Good file"), FDADiscoveryCatalog::Build(MakeFile(), Out, Error));
	Out.MovePlace(Hill, FVector(1.0, 2.0, 3.0));
	const FDADiscoveryPlace* Moved = Out.FindPlace(Hill);
	TestTrue(TEXT("Moved"), Moved && Moved->GetLocation().Equals(FVector(1.0, 2.0, 3.0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADiscoverySaveTest, "DA.Exploration.Save", DADiscoveryTests::TestFlags)
bool FDADiscoverySaveTest::RunTest(const FString& Parameters)
{
	using namespace DADiscoveryTests;
	constexpr uint32 Version = DADiscoveryPersistence::SectionVersion;
	FDADiscoveryRecord Record;
	Record.Add(Hill, DADiscoveryState::Found | DADiscoveryState::Studied);
	Record.Add(TEXT("RemovedLater"), DADiscoveryState::Lead);
	Record.PaidSets = {SetA};
	TArray<uint8> Data;
	DADiscoveryPersistence::WriteRecord(Record, Data);

	FDADiscoveryRecord Loaded;
	FString Error;
	TestTrue(TEXT("Reads back"), DADiscoveryPersistence::ReadRecord(Version, Data, Loaded, Error));
	TestTrue(TEXT("The same"), Loaded.States.OrderIndependentCompareEqual(Record.States) && Loaded.PaidSets == Record.PaidSets);

	FDADiscoveryRecord Untouched;
	TestFalse(TEXT("Another version"), DADiscoveryPersistence::ReadRecord(Version + 1, Data, Untouched, Error));
	for (int32 Length = 0; Length < Data.Num(); ++Length)
	{
		const TArray<uint8> Cut(Data.GetData(), Length);
		if (DADiscoveryPersistence::ReadRecord(Version, Cut, Untouched, Error))
		{
			AddError(FString::Printf(TEXT("Accepted a save cut to %d bytes"), Length));
		}
	}
	TArray<uint8> Longer = Data;
	Longer.Add(0);
	TestFalse(TEXT("Trailing bytes"), DADiscoveryPersistence::ReadRecord(Version, Longer, Untouched, Error));
	FDADiscoveryRecord BadBits;
	BadBits.States.Add(Hill, 0x80);
	TArray<uint8> BadData;
	DADiscoveryPersistence::WriteRecord(BadBits, BadData);
	TestFalse(TEXT("Unknown state bits"), DADiscoveryPersistence::ReadRecord(Version, BadData, Untouched, Error));
	TestTrue(TEXT("Failures leave the record alone"), Untouched.States.IsEmpty() && Untouched.PaidSets.IsEmpty());

	TMap<FName, FString> Firsts;
	Firsts.Add(Hill, TEXT("Edda"));
	TArray<uint8> FirstData;
	DADiscoveryPersistence::WriteFirsts(Firsts, FirstData);
	TMap<FName, FString> LoadedFirsts;
	TestTrue(TEXT("First finders read back"), DADiscoveryPersistence::ReadFirsts(Version, FirstData, LoadedFirsts, Error));
	TestTrue(TEXT("First finders the same"), LoadedFirsts.OrderIndependentCompareEqual(Firsts));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADiscoveryShippedTest, "DA.Exploration.ShippedPlaces", DADiscoveryTests::TestFlags)
bool FDADiscoveryShippedTest::RunTest(const FString& Parameters)
{
	const FDADiscoveryCatalog& Catalog = FDADiscoveryCatalog::Get();
	if (!TestTrue(TEXT("Discoveries.json loads"), Catalog.GetPlaces().Num() >= 50))
	{
		return false;
	}

	// Raioix's loot rule: finished weapons and armour are only ever made by crafters, so they are never found.
	TMap<FName, const FDAItemDataRow*> Items;
	const TArray<FDAItemDataRow> Rows = DAItemDataImport::LoadProjectItems();
	for (const FDAItemDataRow& Row : Rows)
	{
		Items.Add(Row.Id, &Row);
	}
	TestTrue(TEXT("Keepsake items load"), Items.Contains(TEXT("Item_OldKingsSilver")));
	auto CheckFinds = [this, &Items](const FString& Who, const TArray<FDADiscoveryFind>& Finds)
	{
		for (const FDADiscoveryFind& Find : Finds)
		{
			const FDAItemDataRow* const* Row = Items.Find(Find.Item);
			if (Row && !(*Row)->EquipSlot.IsEmpty())
			{
				AddError(FString::Printf(TEXT("%s gives finished gear: %s"), *Who, *Find.Item.ToString()));
			}
		}
	};
	for (const FDADiscoverySet& SetRow : Catalog.GetSets())
	{
		CheckFinds(SetRow.Id.ToString(), SetRow.Rewards);
	}

	// Somebody who studies everything they can reach must end up with every place and every collection.
	FDADiscoveryRecord Record;
	bool bGrew = true;
	while (bGrew)
	{
		bGrew = false;
		for (const FDADiscoveryPlace& Place : Catalog.GetPlaces())
		{
			const FDAStudyOutcome Outcome = FDADiscoveryLogic::Study(Catalog, Record, Place.Id, true);
			if (Outcome.Result == EDAStudyResult::Ok)
			{
				Record = Outcome.Record;
				bGrew = true;
			}
		}
	}
	for (const FDADiscoveryPlace& Place : Catalog.GetPlaces())
	{
		CheckFinds(Place.Id.ToString(), Place.Finds);
		TestTrue(*FString::Printf(TEXT("%s can be reached"), *Place.Id.ToString()), Record.Has(Place.Id, DADiscoveryState::Studied));
		TestTrue(*FString::Printf(TEXT("%s has something to see and to read"), *Place.Id.ToString()), !Place.Sight.IsEmpty() && !Place.Lore.IsEmpty());
	}
	TestEqual(TEXT("Every collection can be finished"), Record.PaidSets.Num(), Catalog.GetSets().Num());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
