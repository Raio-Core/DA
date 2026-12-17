// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for NPC names, inherited family names and titles. No world needed, like the rest of DA.Simulation.
// Run: Window > Test Automation, filter "DA.Simulation.Naming", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Simulation.Naming;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DANpcNaming.h"
#include "DANpcSimTestData.h"

using namespace DANpcSimulationTests;

namespace DANpcNamingTests
{
	const FName Wyrdkin(TEXT("Faction_Wyrdkin"));

	/** A Wyrdkin tanner-ish archetype (the shared baker fixture, re-labelled). */
	UDANpcArchetype* AddWyrdkinBaker(FTestWorldData& Data)
	{
		UDANpcArchetype* Archetype = AddBaker(Data);
		Archetype->FactionId = Wyrdkin;
		Archetype->RoleTitle = FText::FromString(TEXT("baker"));
		return Archetype;
	}

	FDANpcSpawnParams GeneratedParams(bool bRandomSex = true, EDANpcSex Sex = EDANpcSex::Female)
	{
		FDANpcSpawnParams Params = BakerParams();
		Params.DisplayName.Empty();
		Params.bRandomSex = bRandomSex;
		Params.Sex = Sex;
		return Params;
	}

	FDANpcSimContext MakeContext(const FTestWorldData& Data, uint64 Seed, const TArray<FDANamingProfile>* Overrides = nullptr)
	{
		FDANpcSimContext Context = Data.Context();
		Context.WorldSeed = Seed;
		Context.NamingOverrides = Overrides;
		return Context;
	}

	TArray<FString> NamesOf(const FDANpcSimulation& Sim)
	{
		TArray<FString> Names;
		for (const FDANpcRecord& Npc : Sim.GetNpcs())
		{
			Names.Add(Npc.DisplayName);
		}
		return Names;
	}
}

using namespace DANpcNamingTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNamingFactionTest, "DA.Simulation.Naming.NamesComeFromTheFactionProfile", TestFlags)
bool FDANpcNamingFactionTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddWyrdkinBaker(Data);
	FDANpcSimulation Sim;
	const FDANpcSimContext Context = MakeContext(Data, 7);

	const FDANamingProfile* Profile = FDANpcNaming::FindBuiltInProfile(Wyrdkin);
	if (!TestNotNull(TEXT("Wyrdkin has a built-in profile"), Profile))
	{
		return false;
	}

	for (int32 Index = 0; Index < 20; ++Index)
	{
		const FDANpcRecord* Npc = Sim.FindNpc(Sim.AddNpc(Context, GeneratedParams()));
		if (!TestNotNull(TEXT("NPC exists"), Npc))
		{
			return false;
		}
		const TArray<FString>& Given = Npc->Sex == EDANpcSex::Female ? Profile->FemaleNames : Profile->MaleNames;
		TestTrue(TEXT("Given name is from the faction's list for their sex"), Given.Contains(Npc->GivenName));
		TestTrue(TEXT("Family name is from the faction's list"), Profile->FamilyNames.Contains(Npc->FamilyName));
		TestEqual(TEXT("Display name is given + family"), Npc->DisplayName, Npc->GivenName + TEXT(" ") + Npc->FamilyName);
		TestTrue(TEXT("Faction copied from the archetype"), Npc->FactionId == Wyrdkin);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNamingSeedTest, "DA.Simulation.Naming.SameSeedSameNames", TestFlags)
bool FDANpcNamingSeedTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddWyrdkinBaker(Data);

	auto Populate = [&Data](uint64 Seed)
	{
		FDANpcSimulation Sim;
		const FDANpcSimContext Context = MakeContext(Data, Seed);
		for (int32 Index = 0; Index < 15; ++Index)
		{
			Sim.AddNpc(Context, GeneratedParams());
		}
		return NamesOf(Sim);
	};

	TestTrue(TEXT("Same seed replays the same names"), Populate(99) == Populate(99));
	TestTrue(TEXT("A different seed names them differently"), Populate(99) != Populate(100));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNamingFamilyTest, "DA.Simulation.Naming.FamilyNamesPassDownTheLinks", TestFlags)
bool FDANpcNamingFamilyTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddWyrdkinBaker(Data);
	FDANpcSimulation Sim;
	const FDANpcSimContext Context = MakeContext(Data, 3);

	const FDANpcId Father = Sim.AddNpc(Context, GeneratedParams(false, EDANpcSex::Male));
	const FDANpcId Mother = Sim.AddNpc(Context, GeneratedParams(false, EDANpcSex::Female));
	const FString FatherFamily = Sim.FindNpc(Father)->FamilyName;
	const FString MotherFamily = Sim.FindNpc(Mother)->FamilyName;

	// Wyrdkin follow the father, whichever order the parents are listed in.
	FDANpcSpawnParams ChildParams = GeneratedParams();
	ChildParams.Family.Parents = { Mother, Father };
	const FDANpcId Child = Sim.AddNpc(Context, ChildParams);
	TestEqual(TEXT("Child takes the father's family name"), Sim.FindNpc(Child)->FamilyName, FatherFamily);
	TestTrue(TEXT("Child is linked to both parents"), Sim.GetKinship(Child, Father) == EDAKinship::Parent && Sim.GetKinship(Child, Mother) == EDAKinship::Parent);

	// A second child of the same parents is a sibling with the same name, and so is a grandchild's line.
	const FDANpcId Sibling = Sim.AddNpc(Context, ChildParams);
	TestEqual(TEXT("Sibling shares the family name"), Sim.FindNpc(Sibling)->FamilyName, FatherFamily);
	FDANpcSpawnParams GrandParams = GeneratedParams();
	GrandParams.Family.Parents = { Child };
	TestEqual(TEXT("Grandchild keeps the line"), Sim.FindNpc(Sim.AddNpc(Context, GrandParams))->FamilyName, FatherFamily);

	// A profile that follows the mother instead.
	TArray<FDANamingProfile> Overrides;
	Overrides.Add(*FDANpcNaming::FindBuiltInProfile(Wyrdkin));
	Overrides[0].SurnameRule = EDASurnameRule::FromMother;
	const FDANpcSimContext MotherLine = MakeContext(Data, 3, &Overrides);
	TestEqual(TEXT("Matrilineal profile: child takes the mother's family name"), Sim.FindNpc(Sim.AddNpc(MotherLine, ChildParams))->FamilyName, MotherFamily);

	// One named parent: that parent's name, whatever the rule.
	FDANpcSpawnParams SingleParent = GeneratedParams();
	SingleParent.Family.Parents = { Mother };
	TestEqual(TEXT("Only the mother is known: her name is used"), Sim.FindNpc(Sim.AddNpc(Context, SingleParent))->FamilyName, MotherFamily);

	// No parent but a sibling: the sibling's name.
	FDANpcSpawnParams ByBrother = GeneratedParams();
	ByBrother.Family.Siblings = { Child };
	TestEqual(TEXT("Linked sibling gives the family name"), Sim.FindNpc(Sim.AddNpc(Context, ByBrother))->FamilyName, FatherFamily);

	// Marrying does not rename anyone.
	const FDANpcId Spouse = Sim.AddNpc(Context, GeneratedParams());
	const FString SpouseFamily = Sim.FindNpc(Spouse)->FamilyName;
	Sim.LinkSpouses(Child, Spouse);
	TestEqual(TEXT("Spouse keeps their family name"), Sim.FindNpc(Spouse)->FamilyName, SpouseFamily);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNamingEitherParentTest, "DA.Simulation.Naming.EitherParentRuleIsSeeded", TestFlags)
bool FDANpcNamingEitherParentTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddWyrdkinBaker(Data);
	TArray<FDANamingProfile> Overrides;
	Overrides.Add(*FDANpcNaming::FindBuiltInProfile(Wyrdkin));
	Overrides[0].SurnameRule = EDASurnameRule::Either;

	FDANpcSimulation Sim;
	const FDANpcSimContext Context = MakeContext(Data, 11, &Overrides);
	const FDANpcId Father = Sim.AddNpc(Context, GeneratedParams(false, EDANpcSex::Male));
	const FDANpcId Mother = Sim.AddNpc(Context, GeneratedParams(false, EDANpcSex::Female));

	// Make sure the parents differ, otherwise the test could not tell the choices apart.
	FDANpcSpawnParams Params = GeneratedParams();
	Params.Family.Parents = { Father, Mother };
	TSet<FString> Families;
	for (int32 Index = 0; Index < 40; ++Index)
	{
		const FString Family = Sim.FindNpc(Sim.AddNpc(Context, Params))->FamilyName;
		TestTrue(TEXT("Child takes one of the two parents' names"), Family == Sim.FindNpc(Father)->FamilyName || Family == Sim.FindNpc(Mother)->FamilyName);
		Families.Add(Family);
	}
	if (Sim.FindNpc(Father)->FamilyName != Sim.FindNpc(Mother)->FamilyName)
	{
		TestEqual(TEXT("Over 40 children both parents' names turn up"), Families.Num(), 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNamingWrittenNameTest, "DA.Simulation.Naming.WrittenNamesAreKeptAndInherited", TestFlags)
bool FDANpcNamingWrittenNameTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	AddWyrdkinBaker(Data);
	FDANpcSimulation Sim;
	const FDANpcSimContext Context = MakeContext(Data, 5);

	FDANpcSpawnParams Written = BakerParams();
	Written.DisplayName = TEXT("  Old Hob Marsh ");
	Written.bRandomSex = false;
	Written.Sex = EDANpcSex::Male;
	const FDANpcId Hob = Sim.AddNpc(Context, Written);
	const FDANpcRecord* Npc = Sim.FindNpc(Hob);
	TestEqual(TEXT("Written name is used as given, trimmed"), Npc->DisplayName, FString(TEXT("Old Hob Marsh")));
	TestEqual(TEXT("Split at the last space: given"), Npc->GivenName, FString(TEXT("Old Hob")));
	TestEqual(TEXT("Split at the last space: family"), Npc->FamilyName, FString(TEXT("Marsh")));

	FDANpcSpawnParams ChildParams = GeneratedParams();
	ChildParams.Family.Parents = { Hob };
	TestEqual(TEXT("A child inherits a written family name"), Sim.FindNpc(Sim.AddNpc(Context, ChildParams))->FamilyName, FString(TEXT("Marsh")));

	FDANpcSpawnParams OneWord = BakerParams();
	OneWord.DisplayName = TEXT("Hob");
	const FDANpcRecord* Single = Sim.FindNpc(Sim.AddNpc(Context, OneWord));
	TestTrue(TEXT("One word is a given name with no family name"), Single->GivenName == TEXT("Hob") && Single->FamilyName.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNamingTitleTest, "DA.Simulation.Naming.TitleFromFactionStandingAndRole", TestFlags)
bool FDANpcNamingTitleTest::RunTest(const FString& Parameters)
{
	FTestWorldData Data;
	UDANpcArchetype* Archetype = AddWyrdkinBaker(Data);
	FDANpcSimulation Sim;
	const FDANpcSimContext Context = MakeContext(Data, 1);

	FDANpcSpawnParams Params = BakerParams();
	Params.DisplayName = TEXT("Edda Wainwright");
	const FDANamingProfile& Profile = FDANpcNaming::FindProfile(nullptr, Wyrdkin);

	FDANpcId Id = Sim.AddNpc(Context, Params);
	TestEqual(TEXT("Common NPC"), FDANpcNaming::MakeTitle(*Sim.FindNpc(Id), Archetype, Profile), FString(TEXT("Edda Wainwright, Wyrdkin baker")));

	Params.Standing = EDANpcStanding::Journeyman;
	Id = Sim.AddNpc(Context, Params);
	TestEqual(TEXT("Journeyman"), FDANpcNaming::MakeTitle(*Sim.FindNpc(Id), Archetype, Profile), FString(TEXT("Edda Wainwright, Wyrdkin journeyman baker")));

	Params.Standing = EDANpcStanding::Master;
	Id = Sim.AddNpc(Context, Params);
	TestEqual(TEXT("Master"), FDANpcNaming::MakeTitle(*Sim.FindNpc(Id), Archetype, Profile), FString(TEXT("Edda Wainwright, Wyrdkin master baker")));

	TestEqual(TEXT("No archetype: faction only"), FDANpcNaming::MakeTitle(*Sim.FindNpc(Id), nullptr, FDANpcNaming::FindProfile(nullptr, Wyrdkin)),
		FString(TEXT("Edda Wainwright, Wyrdkin master")));

	// An NPC with no faction gets the generic profile: no faction word.
	Archetype->FactionId = NAME_None;
	Params.Standing = EDANpcStanding::Common;
	Id = Sim.AddNpc(Context, Params);
	const FDANamingProfile& Generic = FDANpcNaming::FindProfile(nullptr, Sim.FindNpc(Id)->FactionId);
	TestEqual(TEXT("No faction"), FDANpcNaming::MakeTitle(*Sim.FindNpc(Id), Archetype, Generic), FString(TEXT("Edda Wainwright, baker")));

	// No role either: just the name.
	Archetype->RoleTitle = FText::GetEmpty();
	TestEqual(TEXT("No role"), FDANpcNaming::MakeTitle(*Sim.FindNpc(Id), Archetype, Generic), FString(TEXT("Edda Wainwright")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcNamingProfilesTest, "DA.Simulation.Naming.EveryFactionHasEnoughNames", TestFlags)
bool FDANpcNamingProfilesTest::RunTest(const FString& Parameters)
{
	const TCHAR* Factions[] = { TEXT("Faction_EmberCrown"), TEXT("Faction_Wyrdkin"), TEXT("Faction_GreyCloister"), TEXT("Faction_SteppeHosts"), TEXT("Faction_FreeCompanies") };
	TSet<FString> FirstFemaleNames;
	for (const TCHAR* Faction : Factions)
	{
		const FDANamingProfile* Profile = FDANpcNaming::FindBuiltInProfile(Faction);
		if (!TestNotNull(*FString::Printf(TEXT("%s has a profile"), Faction), Profile))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s has a faction word"), Faction), !Profile->FactionAdjective.IsEmpty());
		TestTrue(*FString::Printf(TEXT("%s has 10+ female, male and family names"), Faction),
			Profile->FemaleNames.Num() >= 10 && Profile->MaleNames.Num() >= 10 && Profile->FamilyNames.Num() >= 10);
		TestEqual(TEXT("No duplicate given names"), TSet<FString>(Profile->FemaleNames).Num() + TSet<FString>(Profile->MaleNames).Num(),
			Profile->FemaleNames.Num() + Profile->MaleNames.Num());
		FirstFemaleNames.Add(Profile->FemaleNames[0]);
	}
	TestEqual(TEXT("Cultures do not share their first names"), FirstFemaleNames.Num(), 5);

	const FDANamingProfile& Unknown = FDANpcNaming::FindProfile(nullptr, TEXT("Faction_Nobody"));
	TestTrue(TEXT("Unknown faction falls back to the generic profile"), Unknown.Faction.IsNone() && !Unknown.FamilyNames.IsEmpty() && Unknown.FactionAdjective.IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
