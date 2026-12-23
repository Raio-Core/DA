// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for what the journal of discoveries says. Run: Automation RunTests DA.UI.Journal

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Journal/DAUIJournalLogic.h"

namespace DAUIJournalTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDADiscoveryCatalog MakeCatalog()
	{
		FDADiscoveryFile File;
		FDADiscoverySet SetRow;
		SetRow.Id = TEXT("Bells");
		SetRow.Name = TEXT("Buried Bells");
		SetRow.Title = TEXT("Bell-Finder");
		File.Sets = {SetRow};
		for (const TCHAR* Id : {TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four")})
		{
			FDADiscoveryPlace Place;
			Place.Id = Id;
			Place.Name = FString(TEXT("Bell ")) + Id;
			Place.Set = SetRow.Id;
			Place.Sight = TEXT("SIGHT");
			Place.Lore = TEXT("LORE");
			Place.Riddle = TEXT("RIDDLE");
			File.Places.Add(Place);
		}
		FDADiscoveryCatalog Catalog;
		FString Error;
		FDADiscoveryCatalog::Build(MoveTemp(File), Catalog, Error);
		return Catalog;
	}

	FDADiscoveryEntry MakeEntry(const TCHAR* Id, uint8 State)
	{
		FDADiscoveryEntry Entry;
		Entry.Id = Id;
		Entry.State = State;
		return Entry;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIJournalSectionsTest, "DA.UI.Journal.Sections", DAUIJournalTests::TestFlags)
bool FDAUIJournalSectionsTest::RunTest(const FString& Parameters)
{
	using namespace DAUIJournalTests;
	const FDADiscoveryCatalog Catalog = MakeCatalog();
	TestEqual(TEXT("An empty journal shows no collections"), DAUIJournalLogic::MakeSections(Catalog, {}).Num(), 0);

	const TArray<FDADiscoveryEntry> Entries = {
		MakeEntry(TEXT("One"), DADiscoveryState::Found | DADiscoveryState::Studied),
		MakeEntry(TEXT("Two"), DADiscoveryState::Lead),
		MakeEntry(TEXT("Three"), DADiscoveryState::Hinted),
	};
	const TArray<FDAUIJournalSection> Sections = DAUIJournalLogic::MakeSections(Catalog, Entries);
	if (!TestEqual(TEXT("One collection"), Sections.Num(), 1) || !TestEqual(TEXT("Three rows, the unknown fourth left out"), Sections[0].Rows.Num(), 3))
	{
		return false;
	}
	TestTrue(TEXT("Studied place is named and finished with"), Sections[0].Rows[0].Label.ToString().Contains(TEXT("Bell One")) && !Sections[0].Rows[0].bOpen);
	TestFalse(TEXT("A riddle does not name its place"), Sections[0].Rows[1].Label.ToString().Contains(TEXT("Two")));
	TestFalse(TEXT("Nor does something seen from a height"), Sections[0].Rows[2].Label.ToString().Contains(TEXT("Three")));
	TestTrue(TEXT("Count"), Sections[0].Heading.ToString().Contains(TEXT("1/4")) && !Sections[0].bDone);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIJournalPageTest, "DA.UI.Journal.Page", DAUIJournalTests::TestFlags)
bool FDAUIJournalPageTest::RunTest(const FString& Parameters)
{
	using namespace DAUIJournalTests;
	const FDADiscoveryCatalog Catalog = MakeCatalog();
	FText Title;
	FText Body;
	DAUIJournalLogic::MakePage(Catalog, MakeEntry(TEXT("Two"), DADiscoveryState::Lead), Title, Body);
	TestTrue(TEXT("Riddle only"), Body.ToString() == TEXT("RIDDLE") && !Title.ToString().Contains(TEXT("Bell")));
	DAUIJournalLogic::MakePage(Catalog, MakeEntry(TEXT("Two"), DADiscoveryState::Hinted), Title, Body);
	TestFalse(TEXT("Seen from a height tells nothing else"), Body.ToString().Contains(TEXT("SIGHT")) || Title.ToString().Contains(TEXT("Bell")));
	DAUIJournalLogic::MakePage(Catalog, MakeEntry(TEXT("Two"), DADiscoveryState::Found), Title, Body);
	TestTrue(TEXT("Found: what you see, not what you would learn"), Body.ToString().Contains(TEXT("SIGHT")) && !Body.ToString().Contains(TEXT("LORE")));
	DAUIJournalLogic::MakePage(Catalog, MakeEntry(TEXT("Two"), DADiscoveryState::Found | DADiscoveryState::Studied), Title, Body);
	TestTrue(TEXT("Studied: both"), Body.ToString().Contains(TEXT("SIGHT")) && Body.ToString().Contains(TEXT("LORE")));

	TestTrue(TEXT("Finishing names the title"), DAUIJournalLogic::MakeBanner(Catalog, EDADiscoveryNotice::SetDone, TEXT("Bells"), 0).Body.ToString().Contains(TEXT("Bell-Finder")));
	TestTrue(TEXT("Unknown place, no banner"), DAUIJournalLogic::MakeBanner(Catalog, EDADiscoveryNotice::Found, TEXT("Nope"), 0).IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
