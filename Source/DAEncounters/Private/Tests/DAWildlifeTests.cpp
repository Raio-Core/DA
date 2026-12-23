// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Wildlife looks data (CreatureLooks.json) and the built-in hunting tables. Pure: no world, no assets loaded.
// Run: Automation RunTests DA.Encounters.Wildlife

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Enemies/DASpawnTable.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Wildlife/DACreatureLooks.h"

namespace DAWildlifeTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const TCHAR* SampleJson = TEXT(R"json({
		"Creatures": [
			{ "Id": "Animal_Deer", "Looks": [
				{ "Weight": 1, "Mesh": "/Game/P/Stag.Stag", "IdleAnims": ["/Game/P/A.A", "/Game/P/B.B"], "WalkAnim": "/Game/P/W.W",
				  "AttackAnims": { "*": "/Game/P/Antlers.Antlers" }, "DeathAnim": "/Game/P/D.D", "CapsuleRadius": 45, "CapsuleHalfHeight": 75 },
				{ "Weight": 2, "Mesh": "/Game/P/Doe.Doe" },
				{ "Weight": 0, "Mesh": "/Game/P/Never.Never" } ] },
			{ "Id": "Enemy_Wolf", "Looks": [
				{ "Mesh": "/Game/P/Wolf.Wolf", "AttackAnims": { "Bite": "/Game/P/Bite.Bite", "Lunge": "/Game/P/Jump.Jump" } } ] }
		],
		"Birds": [ { "Id": "Crow", "Mesh": "/Game/P/Crow.Crow", "FlyAnim": "/Game/P/Fly.Fly", "IdleAnims": ["/Game/P/Peck.Peck"] } ]
	})json");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWildlifeLooksParseTest, "DA.Encounters.Wildlife.LooksParse", DAWildlifeTests::Flags)
bool FDAWildlifeLooksParseTest::RunTest(const FString& Parameters)
{
	FDACreatureLookSet Set;
	FString Error;
	TestTrue(TEXT("Sample parses"), FDACreatureLooks::ParseJson(DAWildlifeTests::SampleJson, Set, Error));
	TestEqual(TEXT("Two creatures"), Set.Creatures.Num(), 2);
	TestEqual(TEXT("One bird"), Set.Birds.Num(), 1);
	if (const TArray<FDACreatureLook>* Deer = Set.Creatures.Find(TEXT("Animal_Deer")))
	{
		TestEqual(TEXT("Three deer looks"), Deer->Num(), 3);
		const FDACreatureLook& Stag = (*Deer)[0];
		TestEqual(TEXT("Idles kept in order"), Stag.IdleAnims.Num(), 2);
		TestTrue(TEXT("Capsule read"), FMath::IsNearlyEqual(Stag.CapsuleRadius, 45.f) && FMath::IsNearlyEqual(Stag.CapsuleHalfHeight, 75.f));
		TestEqual(TEXT("'*' attack clip for any attack"), Stag.FindAttackAnim(TEXT("Kick")).ToString(), FString(TEXT("/Game/P/Antlers.Antlers")));
		TestTrue(TEXT("Doe has no attack clip"), (*Deer)[1].FindAttackAnim(TEXT("Kick")).IsNull());
	}
	if (const TArray<FDACreatureLook>* Wolf = Set.Creatures.Find(TEXT("Enemy_Wolf")))
	{
		TestEqual(TEXT("Named attack clip"), (*Wolf)[0].FindAttackAnim(TEXT("Lunge")).ToString(), FString(TEXT("/Game/P/Jump.Jump")));
		TestTrue(TEXT("Unknown attack, no '*': none"), (*Wolf)[0].FindAttackAnim(TEXT("Howl")).IsNull());
	}

	TestFalse(TEXT("Not an object"), FDACreatureLooks::ParseJson(TEXT("[1]"), Set, Error));
	TestFalse(TEXT("A look needs a mesh"), FDACreatureLooks::ParseJson(TEXT(R"({"Creatures":[{"Id":"Animal_Fox","Looks":[{}]}]})"), Set, Error));
	TestFalse(TEXT("A look that needs its materials must list some"), FDACreatureLooks::ParseJson(
		TEXT(R"({"Creatures":[{"Id":"Animal_Horse","Looks":[{"Mesh":"/Game/Z.Z","bNeedsMaterials":true}]}]})"), Set, Error));
	TestFalse(TEXT("A bird needs a fly clip"), FDACreatureLooks::ParseJson(TEXT(R"({"Birds":[{"Id":"Crow","Mesh":"/Game/A.A"}]})"), Set, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWildlifeLooksPickTest, "DA.Encounters.Wildlife.LooksPick", DAWildlifeTests::Flags)
bool FDAWildlifeLooksPickTest::RunTest(const FString& Parameters)
{
	FDACreatureLookSet Set;
	FString Error;
	FDACreatureLooks::ParseJson(DAWildlifeTests::SampleJson, Set, Error);

	int32 Stags = 0;
	int32 Does = 0;
	for (uint32 Seed = 0; Seed < 300; ++Seed)
	{
		const FDACreatureLook* Look = FDACreatureLooks::Pick(Set, TEXT("Animal_Deer"), Seed);
		if (!TestNotNull(TEXT("A deer always gets a look"), Look))
		{
			return false;
		}
		TestFalse(TEXT("Weight 0 never picked"), Look->Mesh.ToString().Contains(TEXT("Never")));
		Stags += Look->Mesh.ToString().Contains(TEXT("Stag")) ? 1 : 0;
		Does += Look->Mesh.ToString().Contains(TEXT("Doe")) ? 1 : 0;
	}
	TestTrue(TEXT("Both looks show up, does more often"), Stags > 50 && Does > Stags);
	TestEqual(TEXT("Same seed, same look"), FDACreatureLooks::Pick(Set, TEXT("Animal_Deer"), 7)->Mesh.ToString(),
		FDACreatureLooks::Pick(Set, TEXT("Animal_Deer"), 7)->Mesh.ToString());
	TestNull(TEXT("No entry, no look"), FDACreatureLooks::Pick(Set, TEXT("Animal_Hare"), 1));
	TestNotNull(TEXT("A bird"), FDACreatureLooks::PickBird(Set, 3));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWildlifeTablesTest, "DA.Encounters.Wildlife.HuntingTables", DAWildlifeTests::Flags)
bool FDAWildlifeTablesTest::RunTest(const FString& Parameters)
{
	auto Has = [](const UDASpawnTable* Table, const TCHAR* Id)
	{
		return Table && Table->Entries.ContainsByPredicate([Id](const FDASpawnEntry& Entry) { return Entry.Enemy.PrimaryAssetName == FName(Id); });
	};
	const UDASpawnTable* Lowland = DAEnemyPresets::CreateHuntingGroundsTable(nullptr);
	const UDASpawnTable* Upland = DAEnemyPresets::CreateUplandsTable(nullptr);
	TestTrue(TEXT("Foxes in the hunting grounds"), Has(Lowland, TEXT("Animal_Fox")));
	TestTrue(TEXT("Wolves in the uplands"), Has(Upland, TEXT("Enemy_Wolf")));
	TestFalse(TEXT("No boar in the uplands"), Has(Upland, TEXT("Animal_Boar")));
	const UDASpawnTable* Herds = DAEnemyPresets::CreateWildHerdsTable(nullptr);
	TestTrue(TEXT("Horses in the wild herds"), Has(Herds, TEXT("Animal_Horse")));
	TestFalse(TEXT("No wolves among the wild herds"), Has(Herds, TEXT("Enemy_Wolf")));
	for (const UDASpawnTable* Table : {Upland, Herds})
	{
		for (const FDASpawnEntry& Entry : Table->Entries)
		{
			TestNotNull(*FString::Printf(TEXT("%s is a preset"), *Entry.Enemy.PrimaryAssetName.ToString()),
				DAEnemyPresets::FindPreset(Entry.Enemy.PrimaryAssetName));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWildlifeShippedLooksTest, "DA.Encounters.Wildlife.ShippedLooks", DAWildlifeTests::Flags)
bool FDAWildlifeShippedLooksTest::RunTest(const FString& Parameters)
{
	// Reads the real data file but loads no pack asset, so it passes on a machine without the packs.
	FString Json;
	if (!TestTrue(TEXT("CreatureLooks.json is there"), FFileHelper::LoadFileToString(Json, *(FPaths::ProjectContentDir() / TEXT("DarkAge/Data/CreatureLooks.json")))))
	{
		return false;
	}
	FDACreatureLookSet Set;
	FString Error;
	if (!TestTrue(TEXT("It parses"), FDACreatureLooks::ParseJson(Json, Set, Error)))
	{
		AddError(Error);
		return false;
	}
	const TArray<FDACreatureLook>* Horse = Set.Creatures.Find(TEXT("Animal_Horse"));
	if (TestNotNull(TEXT("Wild horses have looks"), Horse))
	{
		for (const FDACreatureLook& Look : *Horse)
		{
			TestTrue(TEXT("No zebra stripes: the coat is required"), Look.bNeedsMaterials && Look.Materials.Num() > 0);
			TestFalse(TEXT("It can walk"), Look.WalkAnim.IsNull());
			TestFalse(TEXT("It can gallop"), Look.RunAnim.IsNull());
		}
	}
	for (const TCHAR* Id : {TEXT("Stand_Horse"), TEXT("Stand_SaddledHorse"), TEXT("Stand_Pig"), TEXT("Stand_Rat")})
	{
		const TArray<FDACreatureLook>* Looks = Set.Creatures.Find(Id);
		if (TestNotNull(Id, Looks))
		{
			TestTrue(*FString::Printf(TEXT("%s has an idle clip"), Id), Looks->Num() > 0 && (*Looks)[0].IdleAnims.Num() > 0);
		}
	}
	return true;
}

#endif
