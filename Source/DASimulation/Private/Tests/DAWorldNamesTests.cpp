// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Display names for faction and region IDs (World.json), and the readable fallback for IDs the file does not know.
// Run: UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Simulation.WorldNames;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "World/DAWorldNames.h"

namespace DAWorldNamesTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldNamesReadableTest, "DA.Simulation.WorldNames.ReadableIds", DAWorldNamesTests::Flags)
bool FDAWorldNamesReadableTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Region prefix and camel case"), FDAWorldNames::ReadableId(TEXT("Region_GreatMarsh")), FString(TEXT("Great Marsh")));
	TestEqual(TEXT("Market region prefix"), FDAWorldNames::ReadableId(TEXT("MarketRegion_Heartland")), FString(TEXT("Heartland")));
	TestEqual(TEXT("Faction prefix"), FDAWorldNames::ReadableId(TEXT("Faction_EmberCrown")), FString(TEXT("Ember Crown")));
	TestEqual(TEXT("Underscores"), FDAWorldNames::ReadableId(TEXT("Region_Old_Mill")), FString(TEXT("Old Mill")));
	TestEqual(TEXT("No prefix"), FDAWorldNames::ReadableId(TEXT("Ashford")), FString(TEXT("Ashford")));
	TestEqual(TEXT("None is empty"), FDAWorldNames::ReadableId(NAME_None), FString());
	TestEqual(TEXT("Capitalise"), FDAWorldNames::Capitalise(TEXT("the Hearthcrown")), FString(TEXT("The Hearthcrown")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldNamesParseTest, "DA.Simulation.WorldNames.ParseAndLookUp", DAWorldNamesTests::Flags)
bool FDAWorldNamesParseTest::RunTest(const FString& Parameters)
{
	const FString Json = TEXT(R"({
		"WorldName": "the Sundered Reach",
		"Factions": [ {"Id": "Faction_EmberCrown", "Name": "the Hearthcrown", "Adjective": "Hearthcrown", "Capital": "Kingshearth"} ],
		"Regions": [ {"Id": "Region_GreatMarsh", "Name": "the Great Marsh", "Kind": "marsh", "Faction": ""}, {"Id": "", "Name": "dropped"} ]
	})");
	FDAWorldNames Names;
	FString Error;
	if (!TestTrue(TEXT("Parses"), FDAWorldNames::ParseJson(Json, Names, Error)))
	{
		return false;
	}
	TestEqual(TEXT("One faction"), Names.NumFactions(), 1);
	TestEqual(TEXT("Row with no ID dropped"), Names.NumRegions(), 1);
	TestEqual(TEXT("Region name"), Names.RegionName(TEXT("Region_GreatMarsh")), FString(TEXT("the Great Marsh")));
	TestEqual(TEXT("Unknown region made readable"), Names.RegionName(TEXT("Region_OldMill")), FString(TEXT("Old Mill")));
	TestEqual(TEXT("Faction name"), Names.FactionName(TEXT("Faction_EmberCrown")), FString(TEXT("the Hearthcrown")));
	TestEqual(TEXT("Faction at the start of a sentence"), Names.FactionNameAtStart(TEXT("Faction_EmberCrown")), FString(TEXT("The Hearthcrown")));
	TestEqual(TEXT("Faction adjective"), Names.FactionAdjective(TEXT("Faction_EmberCrown")), FString(TEXT("Hearthcrown")));
	TestEqual(TEXT("Unknown faction made readable"), Names.FactionName(TEXT("Faction_Nobody")), FString(TEXT("Nobody")));
	TestEqual(TEXT("None stays empty"), Names.RegionName(NAME_None), FString());
	TestFalse(TEXT("Bad JSON fails"), FDAWorldNames::ParseJson(TEXT("[1,2"), Names, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldNamesFileTest, "DA.Simulation.WorldNames.ProjectFileNamesEveryPower", DAWorldNamesTests::Flags)
bool FDAWorldNamesFileTest::RunTest(const FString& Parameters)
{
	const FDAWorldNames& Names = FDAWorldNames::Get();
	TestEqual(TEXT("World.json names the ten powers"), Names.NumFactions(), 10);
	TestTrue(TEXT("World.json names the regions"), Names.NumRegions() > 12);
	TestEqual(TEXT("Approved name for EmberCrown"), Names.FactionName(TEXT("Faction_EmberCrown")), FString(TEXT("the Hearthcrown")));
	TestEqual(TEXT("Approved adjective for Wyrdkin"), Names.FactionAdjective(TEXT("Faction_Wyrdkin")), FString(TEXT("Barrow")));
	return true;
}

#endif
