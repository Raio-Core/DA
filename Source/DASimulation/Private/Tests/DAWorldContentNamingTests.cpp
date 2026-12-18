// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Faction names from world content (Content/DarkAge/Data/Naming.json). Pure apart from reading that file.
// Run: Window > Test Automation, filter "DA.Simulation.WorldContent".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcArchetypePresets.h"
#include "DANpcNaming.h"
#include "DANpcSimTestData.h"

using namespace DANpcSimulationTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldContentNamingParseTest, "DA.Simulation.WorldContent.NamingJsonParsesAndMerges", TestFlags)
bool FDAWorldContentNamingParseTest::RunTest(const FString& Parameters)
{
	const FString Json = TEXT(R"([
		{"Faction":"Faction_Wyrdkin","FactionAdjective":"Barrow","FemaleNames":["Hild"],"MaleNames":["Bram"],"FamilyNames":["the Smith"],"SurnameRule":"FromMother"},
		{"FactionAdjective":"No faction, dropped"}
	])");
	TArray<FDANamingProfile> Profiles;
	FString Error;
	if (!TestTrue(TEXT("Parses"), FDANpcNaming::ParseProfilesJson(Json, Profiles, Error)) || !TestEqual(TEXT("Profile with no faction dropped"), Profiles.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("Surname rule read by name"), Profiles[0].SurnameRule, EDASurnameRule::FromMother);
	TestEqual(TEXT("Adjective"), Profiles[0].FactionAdjective, FString(TEXT("Barrow")));
	TestFalse(TEXT("Bad JSON fails"), FDANpcNaming::ParseProfilesJson(TEXT("[{"), Profiles, Error));

	FDANamingProfile FromSettings;
	FromSettings.Faction = TEXT("Faction_Wyrdkin");
	FromSettings.FactionAdjective = TEXT("Settings wins");
	FDANamingProfile Other;
	Other.Faction = TEXT("Faction_Rootwise");
	FDANpcNaming::ParseProfilesJson(Json, Profiles, Error);
	Profiles.Add(Other);
	const TArray<FDANamingProfile> Merged = FDANpcNaming::MergeProfiles(Profiles, {FromSettings});
	TestEqual(TEXT("One profile per faction"), Merged.Num(), 2);
	TestEqual(TEXT("Project Settings replaces data"), FDANpcNaming::FindProfile(&Merged, TEXT("Faction_Wyrdkin")).FactionAdjective, FString(TEXT("Settings wins")));
	TestEqual(TEXT("Data kept where Settings is silent"), FDANpcNaming::FindProfile(&Merged, TEXT("Faction_Rootwise")).Faction, FName(TEXT("Faction_Rootwise")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldContentNamingFileTest, "DA.Simulation.WorldContent.EveryFactionHasNames", TestFlags)
bool FDAWorldContentNamingFileTest::RunTest(const FString& Parameters)
{
	const TArray<FDANamingProfile> Profiles = FDANpcNaming::LoadDataProfiles();
	const TArray<FName> Factions = DANpcArchetypePresets::GetFactions();
	TestEqual(TEXT("Ten factions have archetype presets"), Factions.Num(), 10);
	for (const FName Faction : Factions)
	{
		const FDANamingProfile* Profile = Profiles.FindByPredicate([Faction](const FDANamingProfile& P) { return P.Faction == Faction; });
		if (!TestNotNull(*FString::Printf(TEXT("%s has a profile in Naming.json"), *Faction.ToString()), Profile))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s female names"), *Faction.ToString()), Profile->FemaleNames.Num() >= 100);
		TestTrue(*FString::Printf(TEXT("%s male names"), *Faction.ToString()), Profile->MaleNames.Num() >= 100);
		TestTrue(*FString::Printf(TEXT("%s family names"), *Faction.ToString()), Profile->FamilyNames.Num() >= 100);
		TestFalse(*FString::Printf(TEXT("%s adjective"), *Faction.ToString()), Profile->FactionAdjective.IsEmpty());
	}
	return true;
}

#endif
