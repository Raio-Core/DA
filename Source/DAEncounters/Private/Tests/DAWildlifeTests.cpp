// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Wildlife looks data (CreatureLooks.json) and the built-in hunting tables. Pure: no world, no assets loaded.
// Run: Automation RunTests DA.Encounters.Wildlife

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimSequenceBase.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Enemies/DASpawnTable.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Performance/DAPerformanceSettings.h"
#include "Wildlife/DACreatureLooks.h"
#include "Wildlife/DAWildlifeSettings.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWildlifeTownAnimalSleepTest, "DA.Encounters.Wildlife.TownAnimalsWakeBeforeSeen", DAWildlifeTests::Flags)
bool FDAWildlifeTownAnimalSleepTest::RunTest(const FString& Parameters)
{
	// The defaults, not this machine's settings.
	TestTrue(TEXT("Town animals wake before they are drawn"), FDATownAnimalPerformance().WakeDistance > FDACreaturePerformance().DrawDistance);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWildlifeLooksOutfitTest, "DA.Encounters.Wildlife.LooksOutfitAndProps", DAWildlifeTests::Flags)
bool FDAWildlifeLooksOutfitTest::RunTest(const FString& Parameters)
{
	FDACreatureLookSet Set;
	FString Error;
	TestTrue(TEXT("Parses"), FDACreatureLooks::ParseJson(TEXT(R"json({ "Creatures": [
		{ "Id": "Enemy_Bandit", "Looks": [ { "Mesh": "/Game/P/Man.Man", "Outfit": ["/Game/P/Shirt.Shirt", ""],
			"Props": [ { "Mesh": "/Game/P/Sword.Sword", "Socket": "hand_r", "Grip": [0.5, 0.5, 0.1], "Location": [-9, 3, 0], "Rotation": [0, 90, 0], "Scale": 2 } ] } ] },
		{ "Id": "Enemy_Root", "Looks": [ { "Props": [ { "Mesh": "/Game/P/Root.Root" } ] } ] } ] })json"), Set, Error));

	const FDACreatureLook* Bandit = FDACreatureLooks::Pick(Set, TEXT("Enemy_Bandit"), 1);
	if (TestNotNull(TEXT("Bandit"), Bandit) && TestEqual(TEXT("One prop"), Bandit->Props.Num(), 1))
	{
		TestEqual(TEXT("Empty outfit entries are dropped"), Bandit->Outfit.Num(), 1);
		const FDACreatureProp& Sword = Bandit->Props[0];
		TestEqual(TEXT("Socket"), Sword.Socket, FName(TEXT("hand_r")));
		// Whatever the pivot, the grip point lands on Location, and the blade still points up the socket's Z.
		const FBox Bounds(FVector(-10.0, -2.0, 30.0), FVector(10.0, 2.0, 130.0));
		const FTransform Placed = Sword.GetRelativeTransform(Bounds);
		TestTrue(TEXT("Grip in the palm"), Placed.TransformPosition(FVector(0.0, 0.0, 40.0)).Equals(FVector(-9.0, 3.0, 0.0), 0.01));
		TestTrue(TEXT("Tip above it, scaled"), Placed.TransformPosition(FVector(0.0, 0.0, 130.0)).Equals(FVector(-9.0, 3.0, 180.0), 0.01));
	}
	const FDACreatureLook* Root = FDACreatureLooks::Pick(Set, TEXT("Enemy_Root"), 1);
	TestTrue(TEXT("Props alone make a body"), Root && Root->Mesh.IsNull() && Root->Props.Num() == 1);

	TestFalse(TEXT("A prop needs a mesh"), FDACreatureLooks::ParseJson(TEXT(R"({"Creatures":[{"Id":"A","Looks":[{"Mesh":"/Game/A.A","Props":[{}]}]}]})"), Set, Error));
	TestFalse(TEXT("Grip is three numbers"), FDACreatureLooks::ParseJson(TEXT(R"({"Creatures":[{"Id":"A","Looks":[{"Props":[{"Mesh":"/Game/A.A","Grip":[1,2]}]}]}]})"), Set, Error));
	return true;
}

// The shipped file, not a sample: a new enemy preset without a look would be an invisible capsule in the world.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWildlifeLooksShippedTest, "DA.Encounters.Wildlife.EveryPresetHasALook", DAWildlifeTests::Flags)
bool FDAWildlifeLooksShippedTest::RunTest(const FString& Parameters)
{
	// No owned pack has a mesh for these yet. Take an ID off the list when it gets one.
	const TSet<FName> Bodiless = { TEXT("Animal_Hare"), TEXT("Animal_Bear"), TEXT("Enemy_Rootrot_Bear") };

	FString Json;
	if (!TestTrue(TEXT("CreatureLooks.json reads"), FFileHelper::LoadFileToString(Json, *(FPaths::ProjectContentDir() / TEXT("DarkAge/Data/CreatureLooks.json")))))
	{
		return false;
	}
	FDACreatureLookSet Set;
	FString Error;
	if (!TestTrue(TEXT("CreatureLooks.json parses"), FDACreatureLooks::ParseJson(Json, Set, Error)))
	{
		AddError(Error);
		return false;
	}
	const TArray<FName> Presets = DAEnemyPresets::GetAllIds();
	for (const FName Id : Presets)
	{
		if (!Bodiless.Contains(Id))
		{
			TestNotNull(*FString::Printf(TEXT("%s has a look"), *Id.ToString()), FDACreatureLooks::Pick(Set, Id, 1));
		}
	}
	for (const TPair<FName, TArray<FDACreatureLook>>& Entry : Set.Creatures)
	{
		if (Entry.Key.ToString().StartsWith(TEXT("Stand_")))
		{
			continue; // Placed scenery (ADAStandingAnimal), not an enemy.
		}
		TestTrue(*FString::Printf(TEXT("%s is an enemy preset"), *Entry.Key.ToString()), Presets.Contains(Entry.Key));
		// A clip named for an attack the enemy doesn't have never plays: a typo.
		const UDAEnemyDefinition* Definition = DAEnemyPresets::FindPreset(Entry.Key);
		for (const FDACreatureLook& Look : Entry.Value)
		{
			for (const TPair<FName, TSoftObjectPtr<UAnimSequenceBase>>& Attack : Look.AttackAnims)
			{
				TestTrue(*FString::Printf(TEXT("%s has the attack %s"), *Entry.Key.ToString(), *Attack.Key.ToString()), Attack.Key == FName(TEXT("*"))
					|| (Definition && Definition->Attacks.ContainsByPredicate([&Attack](const FDAEnemyAttack& Known) { return Known.Name == Attack.Key; })));
			}
		}
	}
	return true;
}

#endif
