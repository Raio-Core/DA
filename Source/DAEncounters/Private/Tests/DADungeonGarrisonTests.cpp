// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Who lives in a dungeon: packs for each room, the boss and its conditions, drops, and finding the way through doorways.
// Run: Automation RunTests DA.Encounters.Dungeon.Garrison

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Boss/DABossCharacter.h"
#include "Dungeon/DADungeon.h"
#include "Dungeon/DADungeonGarrison.h"
#include "Dungeon/DADungeonKit.h"
#include "Dungeon/DADungeonMap.h"
#include "Dungeon/DADungeonPlanner.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

namespace DADungeonGarrisonTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

	FDADungeonRoom Room(EDADungeonRoomKind Kind, int32 X, int32 Y, int32 Z, int32 SizeX, int32 SizeY)
	{
		FDADungeonRoom Result;
		Result.Kind = Kind;
		Result.Cell = FIntVector(X, Y, Z);
		Result.Size = FIntPoint(SizeX, SizeY);
		return Result;
	}

	FDADungeonDoor Door(int32 X, int32 Y, int32 Z, uint8 Side, bool bArch = false)
	{
		FDADungeonDoor Result;
		Result.Cell = FIntVector(X, Y, Z);
		Result.Side = Side;
		Result.bArch = bArch;
		return Result;
	}

	/** An entrance chamber, a chamber with enemies, and the boss's crypt, in a row along +X. */
	FDADungeonLayout ThreeRooms()
	{
		FDADungeonLayout Layout;
		Layout.Rooms = { Room(EDADungeonRoomKind::Chamber, 0, 0, 0, 3, 3), Room(EDADungeonRoomKind::Chamber, 3, 0, 0, 4, 4), Room(EDADungeonRoomKind::Crypt, 7, 0, 0, 5, 5) };
		Layout.Doors = { Door(2, 1, 0, 0), Door(6, 1, 0, 0) };
		Layout.Markers = { { EDADungeonMarkerKind::Entrance, 0 }, { EDADungeonMarkerKind::Enemies, 1 }, { EDADungeonMarkerKind::Boss, 2 } };
		return Layout;
	}

	int32 CountRole(const TArray<FDADungeonSpawn>& Spawns, EDADungeonEnemyRole Role)
	{
		int32 Count = 0;
		for (const FDADungeonSpawn& Spawn : Spawns)
		{
			Count += Spawn.Role == Role ? 1 : 0;
		}
		return Count;
	}

	bool Same(const TArray<FDADungeonSpawn>& A, const TArray<FDADungeonSpawn>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < A.Num(); ++Index)
		{
			if (A[Index].Enemy != B[Index].Enemy || !A[Index].Floor.Equals(B[Index].Floor) || A[Index].Yaw != B[Index].Yaw)
			{
				return false;
			}
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGarrisonDefaultsTest, "DA.Encounters.Dungeon.Garrison.DefaultsAreUsable", DADungeonGarrisonTests::Flags)
bool FDAGarrisonDefaultsTest::RunTest(const FString& Parameters)
{
	const FDADungeonGarrisonRules Rules;
	TSet<FName> Enemies = { Rules.Boss.Boss };
	const auto Collect = [&Enemies](const TArray<FDADungeonEnemyCount>& Counts)
	{
		for (const FDADungeonEnemyCount& Count : Counts)
		{
			Enemies.Add(Count.Enemy);
		}
	};
	for (const FDADungeonPack& Pack : Rules.Packs)
	{
		Collect(Pack.Enemies);
	}
	Collect(Rules.Boss.Retinue);
	for (const FDADungeonBossWave& Wave : Rules.Boss.Waves)
	{
		Collect(Wave.Enemies);
	}
	const TArray<FString> EnemyOptions = UDADungeonGarrison::GetEnemyOptions();
	const TArray<FString> DropOptions = UDADungeonGarrison::GetDropOptions();
	const TStrongObjectPtr<UPackage> Package(NewObject<UPackage>(nullptr, TEXT("/Temp/DAGarrisonDefaults"), RF_Transient));
	for (const FName Id : Enemies)
	{
		const UDAEnemyDefinition* Definition = DAEnemyPresets::FindPreset(Id);
		if (!TestNotNull(*FString::Printf(TEXT("%s is an enemy"), *Id.ToString()), Definition))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s can be picked in the details panel"), *Id.ToString()), EnemyOptions.Contains(Id.ToString()));
		TestEqual(*FString::Printf(TEXT("%s is one of the dead"), *Id.ToString()), Definition->Faction, DAEnemyPresets::UndeadFaction);
		TestEqual(*FString::Printf(TEXT("%s carries no coin"), *Id.ToString()), Definition->Loot.MaxCoins, 0);
		for (const FDALootEntry& Entry : Definition->Loot.Entries)
		{
			const UDAItemDefinition* Item = DAItemPresets::CreateItem(Entry.Item.GetItemId(), Package.Get());
			TestTrue(*FString::Printf(TEXT("%s drops no finished gear: %s"), *Id.ToString(), *Entry.Item.GetItemId().ToString()),
				Item && !Item->IsEquippable() && !Item->bIsWeapon);
			TestTrue(*FString::Printf(TEXT("%s is offered as a drop"), *Entry.Item.GetItemId().ToString()), DropOptions.Contains(Entry.Item.GetItemId().ToString()));
		}
	}
	TestFalse(TEXT("Swords are not offered as a drop"), DropOptions.Contains(TEXT("Item_Sword")));
	TestFalse(TEXT("Nor is mail"), DropOptions.Contains(TEXT("Item_MailShirt")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGarrisonSeedsTest, "DA.Encounters.Dungeon.Garrison.EveryGeneratedBarrowIsHeld", DADungeonGarrisonTests::Flags)
bool FDAGarrisonSeedsTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonGarrisonTests;
	FDADungeonGarrisonRules Rules;
	Rules.TreasureGuardChance = 100;
	for (int32 Seed = 1; Seed <= 40; ++Seed)
	{
		const FDADungeonLayout Layout = FDADungeonPlanner::Plan(Seed, FDADungeonRules());
		FDADungeonMap Map;
		Map.Build(Layout, FDADungeonKit::Assemble(Layout));
		TArray<FDADungeonSpawn> Spawns = FDADungeonGarrisonPlanner::PlanPacks(Layout, Rules, Seed);
		TestTrue(*FString::Printf(TEXT("Seed %d: same every time"), Seed), Same(Spawns, FDADungeonGarrisonPlanner::PlanPacks(Layout, Rules, Seed)));

		const FString What = FString::Printf(TEXT("Seed %d"), Seed);
		for (const FDADungeonMarker& Marker : Layout.Markers)
		{
			const bool bHeld = Spawns.ContainsByPredicate([&Marker](const FDADungeonSpawn& Spawn) { return Spawn.Room == Marker.Room; });
			const bool bShouldBe = Marker.Kind == EDADungeonMarkerKind::Enemies || Marker.Kind == EDADungeonMarkerKind::Treasure;
			TestEqual(*FString::Printf(TEXT("%s: room %d is held or empty as marked"), *What, Marker.Room), bHeld, bShouldBe);
		}
		const TArray<FDADungeonSpawn> Boss = FDADungeonGarrisonPlanner::PlanBoss(Layout, Rules, Seed);
		TestEqual(*FString::Printf(TEXT("%s: one boss if it has a boss room"), *What), CountRole(Boss, EDADungeonEnemyRole::Boss),
			FDADungeonGarrisonPlanner::FindBossRoom(Layout) == INDEX_NONE ? 0 : 1);
		Spawns.Append(Boss);

		const FVector Entrance = FDADungeonKit::RoomMiddle(Layout.Rooms[0]);
		for (int32 Index = 0; Index < Spawns.Num(); ++Index)
		{
			const FDADungeonSpawn& Spawn = Spawns[Index];
			TestEqual(*FString::Printf(TEXT("%s: enemy %d stands in its room"), *What, Index), Map.FindRoom(Spawn.Floor), Spawn.Room);
			FDADungeonStep Step;
			TestTrue(*FString::Printf(TEXT("%s: enemy %d can walk to the entrance"), *What, Index), Map.FindWay(Spawn.Floor, Entrance, Step));
			for (int32 Other = 0; Other < Index; ++Other)
			{
				TestTrue(*FString::Printf(TEXT("%s: enemies %d and %d stand apart"), *What, Other, Index), FVector::Dist(Spawn.Floor, Spawns[Other].Floor) > 100.0);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGarrisonPacksTest, "DA.Encounters.Dungeon.Garrison.PacksFitTheirRooms", DADungeonGarrisonTests::Flags)
bool FDAGarrisonPacksTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonGarrisonTests;
	FDADungeonLayout Layout;
	Layout.Rooms = { Room(EDADungeonRoomKind::Chamber, 0, 0, 0, 3, 3), Room(EDADungeonRoomKind::Chamber, 10, 0, 0, 2, 2), Room(EDADungeonRoomKind::Crypt, 20, 0, -2, 3, 3) };
	Layout.Markers = { { EDADungeonMarkerKind::Entrance, 0 }, { EDADungeonMarkerKind::Enemies, 1 }, { EDADungeonMarkerKind::Treasure, 2 } };

	const auto MakePack = [](FName Enemy, EDADungeonPackPlace Place, int32 MinRoomCells, int32 MinDepth, bool bGuardsTreasure)
	{
		FDADungeonPack Pack;
		Pack.Place = Place;
		Pack.MinRoomCells = MinRoomCells;
		Pack.MinDepth = MinDepth;
		Pack.bGuardsTreasure = bGuardsTreasure;
		FDADungeonEnemyCount& Count = Pack.Enemies.AddDefaulted_GetRef();
		Count.Enemy = Enemy;
		Count.Min = 2;
		Count.Max = 2;
		return Pack;
	};
	FDADungeonGarrisonRules Rules;
	Rules.TreasureGuardChance = 100;
	Rules.Packs = {
		MakePack(TEXT("Chamber"), EDADungeonPackPlace::Chambers, 0, 0, true),
		MakePack(TEXT("BigChamber"), EDADungeonPackPlace::Chambers, 9, 0, true),
		MakePack(TEXT("DeepChamber"), EDADungeonPackPlace::Chambers, 0, 1, true),
		MakePack(TEXT("DeepCrypt"), EDADungeonPackPlace::Crypts, 9, 2, true),
		MakePack(TEXT("DeeperCrypt"), EDADungeonPackPlace::Crypts, 0, 3, true),
		MakePack(TEXT("NotForTreasure"), EDADungeonPackPlace::Anywhere, 9, 2, false),
	};
	for (uint64 Seed = 1; Seed <= 20; ++Seed)
	{
		const TArray<FDADungeonSpawn> Spawns = FDADungeonGarrisonPlanner::PlanPacks(Layout, Rules, Seed);
		if (TestEqual(TEXT("Two rooms, two in each"), Spawns.Num(), 4))
		{
			TestEqual(TEXT("The only pack for a small chamber at the top"), Spawns[0].Enemy, FName(TEXT("Chamber")));
			TestEqual(TEXT("The only pack for treasure in a crypt two storeys down"), Spawns[3].Enemy, FName(TEXT("DeepCrypt")));
		}
	}

	Rules.TreasureGuardChance = 0;
	TestEqual(TEXT("Treasure can be left unguarded"), FDADungeonGarrisonPlanner::PlanPacks(Layout, Rules, 1).Num(), 2);
	Rules.CountScale = 2.f;
	TestEqual(TEXT("Twice as many"), FDADungeonGarrisonPlanner::PlanPacks(Layout, Rules, 1).Num(), 4);
	Rules.CountScale = 5.f;
	Rules.Packs[0].Enemies[0].Min = Rules.Packs[0].Enemies[0].Max = 20;
	const int32 Crowd = FDADungeonGarrisonPlanner::PlanPacks(Layout, Rules, 1).Num();
	TestTrue(TEXT("Never more than there is room for"), Crowd > 4 && Crowd <= 16);
	Rules.EmptyRoomChance = 100;
	TestEqual(TEXT("Rooms can be left empty"), FDADungeonGarrisonPlanner::PlanPacks(Layout, Rules, 1).Num(), 0);
	Rules.EmptyRoomChance = 0;
	Rules.bEnemies = false;
	TestEqual(TEXT("Everything can be switched off"), FDADungeonGarrisonPlanner::PlanPacks(Layout, Rules, 1).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGarrisonBossRulesTest, "DA.Encounters.Dungeon.Garrison.BossRules", DADungeonGarrisonTests::Flags)
bool FDAGarrisonBossRulesTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonGarrisonTests;
	const FDADungeonLayout Layout = ThreeRooms();
	FDADungeonGarrisonRules Rules;
	const TArray<FDADungeonSpawn> Spawns = FDADungeonGarrisonPlanner::PlanBoss(Layout, Rules, 5);
	if (TestTrue(TEXT("A boss and its retinue"), Spawns.Num() == 3 && Spawns[0].Role == EDADungeonEnemyRole::Boss))
	{
		TestTrue(TEXT("In the middle of its room"), Spawns[0].Floor.Equals(FDADungeonKit::RoomMiddle(Layout.Rooms[2])));
		TestTrue(TEXT("The retinue keeps its distance"), FVector::Dist(Spawns[0].Floor, Spawns[1].Floor) >= 200.0);
	}
	TestTrue(TEXT("The wave comes"), FDADungeonGarrisonPlanner::PlanWave(Layout, Rules, 0, 5).Num() >= 2);
	TestEqual(TEXT("There is no second wave"), FDADungeonGarrisonPlanner::PlanWave(Layout, Rules, 1, 5).Num(), 0);
	Rules.CountScale = 0.f;
	TestEqual(TEXT("The boss is there whatever the scale"), FDADungeonGarrisonPlanner::PlanBoss(Layout, Rules, 5).Num(), 1);
	Rules.Boss.bBoss = false;
	TestEqual(TEXT("The boss can be switched off"), FDADungeonGarrisonPlanner::PlanBoss(Layout, Rules, 5).Num(), 0);

	FDADungeonBossRules Boss;
	TestTrue(TEXT("Nobody need die"), FDADungeonGarrisonPlanner::KilledEnough(Boss, 0, 10));
	Boss.KilledFirst = 50;
	TestFalse(TEXT("Four of nine is not half"), FDADungeonGarrisonPlanner::KilledEnough(Boss, 4, 9));
	TestTrue(TEXT("Five is"), FDADungeonGarrisonPlanner::KilledEnough(Boss, 5, 9));
	Boss.KilledFirst = 100;
	TestTrue(TEXT("An empty dungeon does not lock the boss away"), FDADungeonGarrisonPlanner::KilledEnough(Boss, 0, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGarrisonLootTest, "DA.Encounters.Dungeon.Garrison.LootRules", DADungeonGarrisonTests::Flags)
bool FDAGarrisonLootTest::RunTest(const FString& Parameters)
{
	FDALootTable Own;
	Own.MaxCoins = 10;
	Own.Entries.AddDefaulted_GetRef().Item = FDAItemAmount(TEXT("Item_Bone"), 1);

	FDADungeonLootRule Everyone;
	FDADungeonDrop& Drop = Everyone.Drops.AddDefaulted_GetRef();
	Drop.Item = TEXT("Item_BarrowAlloy");
	Drop.Min = 2;
	Drop.Max = 3;
	Drop.Chance = 2.5f;
	FDADungeonLootRule Ghouls;
	Ghouls.Enemy = TEXT("Ghoul");
	Ghouls.bReplace = true;

	const FDALootTable Added = FDADungeonGarrisonPlanner::LootFor(Own, TEXT("Warrior"), false, { Everyone, Ghouls });
	if (TestEqual(TEXT("Its own drop and one more"), Added.Entries.Num(), 2))
	{
		TestEqual(TEXT("The item"), Added.Entries[1].Item.GetItemId(), FName(TEXT("Item_BarrowAlloy")));
		TestTrue(TEXT("The numbers"), Added.Entries[1].Item.Count == 2 && Added.Entries[1].MaxCount == 3 && Added.Entries[1].ChanceBasisPoints == 250);
	}
	const FDALootTable Replaced = FDADungeonGarrisonPlanner::LootFor(Own, TEXT("Ghoul"), false, { Everyone, Ghouls });
	TestTrue(TEXT("Replaced by nothing"), Replaced.Entries.IsEmpty() && Replaced.MaxCoins == 0);
	TestEqual(TEXT("Rules for everyone leave the boss alone"), FDADungeonGarrisonPlanner::LootFor(Own, TEXT("Wight"), true, { Everyone }).Entries.Num(), 1);
	Everyone.Enemy = TEXT("Wight");
	TestEqual(TEXT("Rules that name the boss do not"), FDADungeonGarrisonPlanner::LootFor(Own, TEXT("Wight"), true, { Everyone }).Entries.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonMapTest, "DA.Encounters.Dungeon.Garrison.WaysThroughDoors", DADungeonGarrisonTests::Flags)
bool FDADungeonMapTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonGarrisonTests;
	// A chamber, stairs down along +X, and a crypt with a coffin in the middle.
	FDADungeonLayout Layout;
	Layout.Rooms = { Room(EDADungeonRoomKind::Chamber, 0, 0, 0, 2, 2), Room(EDADungeonRoomKind::Stairs, 2, 0, 0, 1, 1), Room(EDADungeonRoomKind::Crypt, 4, 0, -1, 3, 3) };
	Layout.Doors = { Door(1, 0, 0, 0, true), Door(3, 0, -1, 0, true) };
	if (!TestTrue(TEXT("A sound layout"), FDADungeonKit::Validate(Layout) == EDADungeonLayoutResult::Ok))
	{
		return false;
	}
	FDADungeonMap Map;
	Map.Build(Layout, FDADungeonKit::Assemble(Layout));
	TestEqual(TEXT("Chamber"), Map.FindRoom(FVector(200.0, 200.0, 0.0)), 0);
	TestEqual(TEXT("Lower half of the stairs"), Map.FindRoom(FVector(1400.0, 200.0, -300.0)), 1);
	TestEqual(TEXT("Rock"), Map.FindRoom(FVector(1000.0, 1000.0, 0.0)), static_cast<int32>(INDEX_NONE));

	FDADungeonStep Step;
	const FVector Below(2600.0, 200.0, -400.0);
	TestTrue(TEXT("There is a way down"), Map.FindWay(FVector(600.0, 200.0, 0.0), Below, Step));
	TestTrue(TEXT("...first to the arch"), Step.Next.Equals(FVector(800.0, 200.0, 0.0)));
	TestTrue(TEXT("...of the length of the walk"), FMath::IsNearlyEqual(Step.Length, 2000.0, 1.0));
	TestTrue(TEXT("From the arch"), Map.FindWay(FVector(780.0, 200.0, 0.0), Below, Step));
	TestTrue(TEXT("...on to the stairs"), Step.Next.Equals(FVector(1000.0, 200.0, 0.0)));
	TestFalse(TEXT("No way out into the rock"), Map.FindWay(FVector(600.0, 200.0, 0.0), FVector(1000.0, 1000.0, 0.0), Step));

	// Across the crypt, past the coffin.
	const FVector Coffin(2200.0, 600.0, -400.0);
	const FVector Far(2600.0, 600.0, -400.0);
	FVector Place(1800.0, 600.0, -400.0);
	double Nearest = FVector::Dist2D(Place, Coffin);
	int32 Strides = 0;
	for (; Strides < 200 && FVector::Dist2D(Place, Far) > 20.0 && Map.FindWay(Place, Far, Step); ++Strides)
	{
		Place += (Step.Next - Place).GetSafeNormal2D() * 20.0;
		Nearest = FMath::Min(Nearest, FVector::Dist2D(Place, Coffin));
	}
	TestTrue(TEXT("Gets across"), FVector::Dist2D(Place, Far) <= 20.0);
	TestTrue(TEXT("Without walking into the coffin"), Nearest > 180.0);

	Layout.Doors.Pop();
	Map.Build(Layout, TArray<FDADungeonPlacement>());
	TestFalse(TEXT("No door, no way"), Map.FindWay(FVector(600.0, 200.0, 0.0), Below, Step));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAGarrisonWorldTest, "DA.Encounters.Dungeon.Garrison.LivesInTheDungeon", DADungeonGarrisonTests::Flags)
bool FDAGarrisonWorldTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonGarrisonTests;
	// The settings class is private to DAGameplay, so it is reached by name.
	UClass* SaveSettings = FindObject<UClass>(nullptr, TEXT("/Script/DAGameplay.DAPersistenceSettings"));
	FBoolProperty* SavingOn = SaveSettings ? FindFProperty<FBoolProperty>(SaveSettings, TEXT("bPersistenceEnabled")) : nullptr;
	if (!TestNotNull(TEXT("Saving can be switched off"), SavingOn))
	{
		return false;
	}
	const bool bOldSaving = SavingOn->GetPropertyValue_InContainer(SaveSettings->GetDefaultObject());
	SavingOn->SetPropertyValue_InContainer(SaveSettings->GetDefaultObject(), false);
	TStrongObjectPtr<UGameInstance> GameInstance(NewObject<UGameInstance>(GEngine));
	GameInstance->InitializeStandalone();
	UWorld* World = GameInstance->GetWorld();
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	SavingOn->SetPropertyValue_InContainer(SaveSettings->GetDefaultObject(), bOldSaving);

	const FDADungeonLayout Layout = ThreeRooms();
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADADungeon* Dungeon = World->SpawnActor<ADADungeon>(FVector(0.0, 0.0, 30000.0), FRotator(0.0, 90.0, 0.0), Always);
	UDADungeonGarrison* Garrison = Dungeon->GetGarrison();
	Garrison->Rules.Boss.KilledFirst = 100;
	TestTrue(TEXT("The layout is taken"), Dungeon->SetLayout(Layout) == EDADungeonLayoutResult::Ok);

	const int32 Guards = Garrison->GetNumAlive();
	TestTrue(TEXT("The middle room is held"), Guards >= 2);
	TestNull(TEXT("The boss waits for the others to die"), Garrison->GetBoss());
	Garrison->RaiseBoss();
	const ADAEnemyCharacter* Boss = Garrison->GetBoss();
	if (TestNotNull(TEXT("The boss can be brought on"), Boss))
	{
		TestTrue(TEXT("It fights in phases"), Boss->IsA<ADABossCharacter>());
		TestEqual(TEXT("It stands in its room"), Dungeon->GetRoomAt(Boss->GetActorLocation()), 2);
	}
	TestEqual(TEXT("With two at its side"), Garrison->GetNumAlive(), Guards + 3);
	Garrison->RaiseBoss();
	TestEqual(TEXT("Only once"), Garrison->GetNumAlive(), Guards + 3);

	Garrison->Rules.Boss.KilledFirst = 0;
	Garrison->Populate();
	TestEqual(TEXT("Filled again, boss and all, without leftovers"), Garrison->GetNumAlive(), Guards + 3);
	Garrison->Rules.bEnemies = false;
	Garrison->Populate();
	TestEqual(TEXT("Switched off"), Garrison->GetNumAlive(), 0);

	GameInstance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
