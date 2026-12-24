// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Bandit hideouts and Rootrot warrens: how they are built, who holds them and what drops there.
// Run: Automation RunTests DA.Encounters.Dungeon.Kinds

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dungeon/DADungeonGarrison.h"
#include "Dungeon/DADungeonKinds.h"
#include "Dungeon/DADungeonKit.h"
#include "Dungeon/DADungeonMap.h"
#include "Dungeon/DADungeonPlanner.h"
#include "Dungeon/DADungeonSettings.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "Items/DAItemTags.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DADungeonKindsTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

	int32 CountOf(const TArray<FDADungeonPlacement>& Placements, EDADungeonPiece Piece)
	{
		int32 Count = 0;
		for (const FDADungeonPlacement& Placement : Placements)
		{
			Count += Placement.Piece == Piece ? 1 : 0;
		}
		return Count;
	}

	bool Same(const TArray<FDADungeonPlacement>& A, const TArray<FDADungeonPlacement>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < A.Num(); ++Index)
		{
			if (A[Index].Piece != B[Index].Piece || !A[Index].Transform.Equals(B[Index].Transform))
			{
				return false;
			}
		}
		return true;
	}

	/** Things on the floor that nobody can stand in. */
	bool IsFurniture(EDADungeonPiece Piece)
	{
		switch (Piece)
		{
		case EDADungeonPiece::Pillar:
		case EDADungeonPiece::Brazier:
		case EDADungeonPiece::Firepit:
		case EDADungeonPiece::TentSheet:
		case EDADungeonPiece::Crate:
		case EDADungeonPiece::Barrel:
		case EDADungeonPiece::TowerPost:
		case EDADungeonPiece::Boulder:
			return true;
		default:
			return false;
		}
	}

	FBox BoundsOf(const FDADungeonPlacement& Placement)
	{
		TArray<FBox> Boxes;
		FDADungeonKit::GetPlaceholder(Placement.Piece, Boxes);
		FBox Bounds(ForceInit);
		for (const FBox& Box : Boxes)
		{
			Bounds += Box.TransformBy(Placement.Transform);
		}
		return Bounds;
	}

	FDADungeonLayout OneRoom(EDADungeonRoomKind Kind, int32 SizeX, int32 SizeY)
	{
		FDADungeonLayout Layout;
		FDADungeonRoom& Room = Layout.Rooms.AddDefaulted_GetRef();
		Room.Kind = Kind;
		Room.Size = FIntPoint(SizeX, SizeY);
		return Layout;
	}

	/** Every enemy a garrison can send. */
	TSet<FName> EnemiesOf(const FDADungeonGarrisonRules& Rules)
	{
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
		return Enemies;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonKindsSeedsTest, "DA.Encounters.Dungeon.Kinds.EverySeedWorks", DADungeonKindsTests::Flags)
bool FDADungeonKindsSeedsTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonKindsTests;
	const UDADungeonSettings* Settings = GetDefault<UDADungeonSettings>();
	for (const ADADungeon* Kind : { static_cast<const ADADungeon*>(GetDefault<ADABanditHideout>()), static_cast<const ADADungeon*>(GetDefault<ADARootrotWarren>()) })
	{
		FDADungeonGarrisonRules Rules = Kind->GetGarrison()->Rules;
		Rules.TreasureGuardChance = 100;
		for (int32 Seed = 1; Seed <= 40; ++Seed)
		{
			const FString What = FString::Printf(TEXT("%s %d"), *Kind->GetClass()->GetName(), Seed);
			const FDADungeonLayout Layout = FDADungeonPlanner::Plan(Seed, Kind->GetRules());
			if (!TestTrue(*(What + TEXT(": good layout")), FDADungeonKit::Validate(Layout) == EDADungeonLayoutResult::Ok))
			{
				continue;
			}
			const TArray<FDADungeonPlacement> Placements = FDADungeonKit::Assemble(Layout, Kind->GetDressing(), Kind->GetKit());
			TestTrue(*(What + TEXT(": same every time")), Same(Placements, FDADungeonKit::Assemble(Layout, Kind->GetDressing(), Kind->GetKit())));
			FDADungeonMap Map;
			Map.Build(Layout, Placements);

			TArray<FBox> Furniture;
			TSet<EDADungeonPiece> Pieces;
			for (const FDADungeonPlacement& Placement : Placements)
			{
				Pieces.Add(Placement.Piece);
				if (IsFurniture(Placement.Piece))
				{
					Furniture.Add(BoundsOf(Placement));
				}
			}
			for (const EDADungeonPiece Piece : Pieces)
			{
				const FDADungeonMesh* Entry = Settings->FindMesh(Piece, Kind->GetKit());
				TestTrue(*FString::Printf(TEXT("%s: piece %d has a mesh"), *What, static_cast<int32>(Piece)), Entry && !Entry->Mesh.IsNull());
			}

			TArray<FDADungeonSpawn> Spawns = FDADungeonGarrisonPlanner::PlanPacks(Layout, Rules, Seed);
			for (const FDADungeonMarker& Marker : Layout.Markers)
			{
				const bool bHeld = Spawns.ContainsByPredicate([&Marker](const FDADungeonSpawn& Spawn) { return Spawn.Room == Marker.Room; });
				const bool bShouldBe = Marker.Kind == EDADungeonMarkerKind::Enemies || Marker.Kind == EDADungeonMarkerKind::Treasure;
				TestEqual(*FString::Printf(TEXT("%s: room %d is held or empty as marked"), *What, Marker.Room), bHeld, bShouldBe);
			}
			Spawns.Append(FDADungeonGarrisonPlanner::PlanBoss(Layout, Rules, Seed));
			const FVector Entrance = FDADungeonKit::RoomMiddle(Layout.Rooms[0]);
			for (const FDADungeonSpawn& Spawn : Spawns)
			{
				FDADungeonStep Step;
				TestTrue(*(What + TEXT(": enemies can walk to the entrance")), Map.FindWay(Spawn.Floor, Entrance, Step));
				TestTrue(*(What + TEXT(": and players to them")), Map.FindWay(Entrance, Spawn.Floor, Step));
				TestFalse(*(What + TEXT(": nobody stands in the furniture")), Furniture.ContainsByPredicate([&Spawn](const FBox& Box)
				{
					// As wide as a character. Furniture on another storey does not count.
					return FMath::Abs(Box.Min.Z - Spawn.Floor.Z) < 100.0 && FVector::Dist2D(Box.GetClosestPointTo(Spawn.Floor), Spawn.Floor) < 34.0;
				}));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonKindsHideoutTest, "DA.Encounters.Dungeon.Kinds.HideoutIsAnOpenCamp", DADungeonKindsTests::Flags)
bool FDADungeonKindsHideoutTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonKindsTests;
	constexpr EDADungeonKitType Hideout = EDADungeonKitType::BanditHideout;
	FDADungeonDressing Dressing = FDADungeonDressing::BanditHideout();
	Dressing.TentChance = 100;

	FDADungeonLayout Layout = OneRoom(EDADungeonRoomKind::Chamber, 1, 1);
	TArray<FDADungeonPlacement> Placements = FDADungeonKit::Assemble(Layout, Dressing, Hideout);
	TestEqual(TEXT("No roof"), CountOf(Placements, EDADungeonPiece::Ceiling), 0);
	TestEqual(TEXT("No stone"), CountOf(Placements, EDADungeonPiece::Wall), 0);
	TestEqual(TEXT("Nine logs on each side"), CountOf(Placements, EDADungeonPiece::PalisadeLog), 36);
	FDADungeonDoor& Door = Layout.Doors.AddDefaulted_GetRef();
	Placements = FDADungeonKit::Assemble(Layout, Dressing, Hideout);
	TestEqual(TEXT("A gate has a beam"), CountOf(Placements, EDADungeonPiece::GateBeam), 1);
	for (const FDADungeonPlacement& Placement : Placements)
	{
		if (Placement.Piece == EDADungeonPiece::PalisadeLog)
		{
			const FBox Log = BoundsOf(Placement);
			TestFalse(TEXT("Nothing stands in the gate"), Log.Max.X > 390.0 && Log.Max.Y > 86.0 && Log.Min.Y < 314.0);
		}
	}
	Door.bArch = true;
	TestEqual(TEXT("A wide gate has only its two posts"), CountOf(FDADungeonKit::Assemble(Layout, Dressing, Hideout), EDADungeonPiece::PalisadeLog), 29);

	Layout = OneRoom(EDADungeonRoomKind::Crypt, 4, 4);
	Placements = FDADungeonKit::Assemble(Layout, Dressing, Hideout);
	TestEqual(TEXT("A tent in every corner"), CountOf(Placements, EDADungeonPiece::TentSheet), 8);
	TestEqual(TEXT("Around a fire"), CountOf(Placements, EDADungeonPiece::Firepit), 1);
	for (const FDADungeonPlacement& Placement : Placements)
	{
		if (Placement.Piece == EDADungeonPiece::TentSheet)
		{
			const FBox Sheet = BoundsOf(Placement);
			TestTrue(TEXT("Tents stand on the ground"), Sheet.Min.Z > -5.0 && Sheet.Min.Z < 5.0 && Sheet.Max.Z > 185.0 && Sheet.Max.Z < 195.0);
		}
	}
	Layout.Doors.AddDefaulted_GetRef().Cell = FIntVector(3, 1, 0);
	TestEqual(TEXT("A gate elsewhere moves no tent"), CountOf(FDADungeonKit::Assemble(Layout, Dressing, Hideout), EDADungeonPiece::TentSheet), 8);
	Layout.Doors[0].Cell = FIntVector(3, 0, 0);
	TestEqual(TEXT("No tent in front of a corner gate"), CountOf(FDADungeonKit::Assemble(Layout, Dressing, Hideout), EDADungeonPiece::TentSheet), 6);
	Layout.Doors.Reset();
	TestEqual(TEXT("No fire that shuts off a small tent yard"),
		CountOf(FDADungeonKit::Assemble(OneRoom(EDADungeonRoomKind::Crypt, 3, 3), Dressing, Hideout), EDADungeonPiece::Firepit), 0);

	Layout.Markers.Add({ EDADungeonMarkerKind::Boss, 0 });
	Placements = FDADungeonKit::Assemble(Layout, Dressing, Hideout);
	TestEqual(TEXT("One tower"), CountOf(Placements, EDADungeonPiece::TowerDeck), 1);
	TestEqual(TEXT("On four posts"), CountOf(Placements, EDADungeonPiece::TowerPost), 4);
	TestEqual(TEXT("Braziers in the other corners"), CountOf(Placements, EDADungeonPiece::Brazier), 3);
	TestEqual(TEXT("No fire under the boss"), CountOf(Placements, EDADungeonPiece::Firepit), 0);
	Dressing.bLookoutTower = false;
	TestEqual(TEXT("The tower can be switched off"), CountOf(FDADungeonKit::Assemble(Layout, Dressing, Hideout), EDADungeonPiece::TowerDeck), 0);

	FVector Flame;
	TestTrue(TEXT("Firepits give light"), FDADungeonKit::GetFlame(EDADungeonPiece::Firepit, Flame));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonKindsWarrenTest, "DA.Encounters.Dungeon.Kinds.WarrenIsRootedCaves", DADungeonKindsTests::Flags)
bool FDADungeonKindsWarrenTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonKindsTests;
	constexpr EDADungeonKitType Warren = EDADungeonKitType::RootrotWarren;
	FDADungeonDressing Dressing = FDADungeonDressing::RootrotWarren();
	Dressing.WallsPerTorch = 0;
	Dressing.HangingRootChance = Dressing.WallRootChance = Dressing.FloorRootChance = Dressing.BoulderChance = 100;
	FDADungeonLayout Layout = OneRoom(EDADungeonRoomKind::Crypt, 2, 2);
	TArray<FDADungeonPlacement> Placements = FDADungeonKit::Assemble(Layout, Dressing, Warren);
	TestEqual(TEXT("A roof"), CountOf(Placements, EDADungeonPiece::Ceiling), 4);
	TestEqual(TEXT("Closed all round"), CountOf(Placements, EDADungeonPiece::Wall), 8);
	TestEqual(TEXT("No graves"), CountOf(Placements, EDADungeonPiece::CryptWall) + CountOf(Placements, EDADungeonPiece::Coffin), 0);
	TestEqual(TEXT("Roots from every ceiling"), CountOf(Placements, EDADungeonPiece::HangingRoots), 4);
	TestEqual(TEXT("On every wall"), CountOf(Placements, EDADungeonPiece::WallRoots), 8);
	TestEqual(TEXT("On every floor"), CountOf(Placements, EDADungeonPiece::FloorRoots), 4);
	TestEqual(TEXT("A boulder in every corner"), CountOf(Placements, EDADungeonPiece::Boulder), 4);
	for (const FDADungeonPlacement& Placement : Placements)
	{
		if (Placement.Piece == EDADungeonPiece::HangingRoots || Placement.Piece == EDADungeonPiece::WallRoots)
		{
			const FBox Roots = BoundsOf(Placement);
			TestTrue(TEXT("Roots stay in the room"), Roots.Min.X > -10.0 && Roots.Min.Y > -10.0 && Roots.Max.X < 810.0 && Roots.Max.Y < 810.0 && Roots.Max.Z < 401.0);
		}
	}

	Dressing.HangingRootChance = Dressing.WallRootChance = Dressing.FloorRootChance = Dressing.BoulderChance = Dressing.StalactiteChance = 0;
	FDADungeonDoor& Door = Layout.Doors.AddDefaulted_GetRef();
	Door.Cell = FIntVector(1, 0, 0);
	Placements = FDADungeonKit::Assemble(Layout, Dressing, Warren);
	TestEqual(TEXT("Rock over the way through"), CountOf(Placements, EDADungeonPiece::Lintel), 1);
	TestEqual(TEXT("...between two boulders"), CountOf(Placements, EDADungeonPiece::Boulder), 2);
	TestEqual(TEXT("...and everything else can be switched off"), Placements.Num(), 4 + 4 + 7 + 3);
	Door.bArch = true;
	TestEqual(TEXT("A wide way has no boulders"), CountOf(FDADungeonKit::Assemble(Layout, Dressing, Warren), EDADungeonPiece::Boulder), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonKindsGarrisonTest, "DA.Encounters.Dungeon.Kinds.WhoLivesThere", DADungeonKindsTests::Flags)
bool FDADungeonKindsGarrisonTest::RunTest(const FString& Parameters)
{
	using namespace DADungeonKindsTests;
	const FDADungeonGarrisonRules Hideout = FDADungeonGarrisonRules::BanditHideout();
	const FDADungeonGarrisonRules Warren = FDADungeonGarrisonRules::RootrotWarren();
	const TArray<FString> EnemyOptions = UDADungeonGarrison::GetEnemyOptions();
	const TArray<FString> DropOptions = UDADungeonGarrison::GetDropOptions();
	const auto Check = [&](const FDADungeonGarrisonRules& Rules, FName Faction)
	{
		for (const FName Id : EnemiesOf(Rules))
		{
			const UDAEnemyDefinition* Definition = DAEnemyPresets::FindPreset(Id);
			if (TestNotNull(*FString::Printf(TEXT("%s is an enemy"), *Id.ToString()), Definition))
			{
				TestEqual(*FString::Printf(TEXT("%s belongs there"), *Id.ToString()), Definition->Faction, Faction);
				TestTrue(*FString::Printf(TEXT("%s can be picked"), *Id.ToString()), EnemyOptions.Contains(Id.ToString()));
			}
		}
		for (const FDADungeonLootRule& Rule : Rules.Loot)
		{
			TestTrue(TEXT("Loot rules name someone who is there"), Rule.Enemy.IsNone() || EnemiesOf(Rules).Contains(Rule.Enemy));
			for (const FDADungeonDrop& Drop : Rule.Drops)
			{
				TestTrue(*FString::Printf(TEXT("%s may drop"), *Drop.Item.ToString()), DropOptions.Contains(Drop.Item.ToString()));
			}
		}
		for (const FName Salvage : { Rules.Salvage.Weapons, Rules.Salvage.MetalArmour, Rules.Salvage.LeatherArmour })
		{
			TestTrue(*FString::Printf(TEXT("%s may drop"), *Salvage.ToString()), DropOptions.Contains(Salvage.ToString()));
		}
	};
	Check(Hideout, DAEnemyPresets::OutlawFaction);
	Check(Warren, DAEnemyPresets::RootrotFaction);
	TestTrue(TEXT("Outlaws carry coin"), Hideout.bCoin);
	TestFalse(TEXT("The Rootrot does not"), Warren.bCoin);
	TestTrue(TEXT("A barrow keeps the old rules"), FDADungeonGarrisonRules().bCoin && !FDADungeonGarrisonRules().Salvage.bSalvage);

	const TStrongObjectPtr<UPackage> Package(NewObject<UPackage>(nullptr, TEXT("/Temp/DADungeonKinds"), RF_Transient));
	const UDAItemDefinition* Core = DAItemPresets::CreateItem(TEXT("Item_RootrotCore"), Package.Get());
	TestTrue(TEXT("The Rootrot core is a catalyst"), Core && Core->ItemTags.HasTag(DAItemTags::Item_Material_Catalyst));

	const UDAItemDefinition* Sword = DAItemPresets::CreateItem(TEXT("Item_Sword"), Package.Get());
	const UDAItemDefinition* Mail = DAItemPresets::CreateItem(TEXT("Item_MailShirt"), Package.Get());
	const UDAItemDefinition* Jerkin = DAItemPresets::CreateItem(TEXT("Item_LeatherJerkin"), Package.Get());
	const UDAItemDefinition* Robe = DAItemPresets::CreateItem(TEXT("Item_Robe"), Package.Get());
	if (!TestTrue(TEXT("The gear exists"), Sword && Mail && Jerkin && Robe))
	{
		return false;
	}
	FDADungeonSalvage Salvage;
	FDALootEntry Entry;
	Entry.Item = FDAItemAmount(TEXT("Item_Sword"), 1);
	Entry.ChanceBasisPoints = 400;
	TestFalse(TEXT("Switched off, nothing is salvaged"), Salvage.Convert(Entry, *Sword));
	Salvage.bSalvage = true;
	TestTrue(TEXT("A sword is"), Salvage.Convert(Entry, *Sword));
	TestEqual(TEXT("...as a broken weapon"), Entry.Item.GetItemId(), FName(TEXT("Item_BrokenWeapon")));
	TestEqual(TEXT("...three times as often"), Entry.ChanceBasisPoints, 1200);
	Entry.ChanceBasisPoints = 9000;
	Salvage.Convert(Entry, *Sword);
	TestEqual(TEXT("...but never above always"), Entry.ChanceBasisPoints, 10000);
	TestEqual(TEXT("Mail"), Salvage.For(*Mail), FName(TEXT("Item_SplitMail")));
	TestEqual(TEXT("Leather"), Salvage.For(*Jerkin), FName(TEXT("Item_TornLeathers")));
	TestTrue(TEXT("Cloth leaves nothing"), Salvage.For(*Robe).IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADungeonKindsGatesTest, "DA.Encounters.Dungeon.Kinds.GatesAndConsoleWords", DADungeonKindsTests::Flags)
bool FDADungeonKindsGatesTest::RunTest(const FString& Parameters)
{
	const ADADungeonGate* Barrow = GetDefault<ADADungeonGate>();
	const ADADungeonGate* Hideout = GetDefault<ADABanditHideoutGate>();
	const ADADungeonGate* Warren = GetDefault<ADARootrotWarrenGate>();
	TestTrue(TEXT("The hideout's gate leads to a hideout"), Hideout->DungeonClass == ADABanditHideout::StaticClass());
	TestTrue(TEXT("The warren's gate leads to a warren"), Warren->DungeonClass == ADARootrotWarren::StaticClass());
	TestTrue(TEXT("Three separate lockouts"), Hideout->DungeonId != Barrow->DungeonId && Warren->DungeonId != Barrow->DungeonId && Hideout->DungeonId != Warren->DungeonId);
	TestTrue(TEXT("A plain dungeon is a barrow"), GetDefault<ADADungeon>()->GetKit() == EDADungeonKitType::Barrow);

	TArray<FString> Rest;
	TestTrue(TEXT("Nothing means a barrow"), DADungeonKinds::TakeKind({}, Rest) == ADADungeon::StaticClass());
	TestTrue(TEXT("Hideout"), DADungeonKinds::TakeKind({ TEXT("Hideout"), TEXT("7") }, Rest) == ADABanditHideout::StaticClass());
	TestTrue(TEXT("The numbers are left"), Rest.Num() == 1 && Rest[0] == TEXT("7"));
	const TSubclassOf<ADADungeon> Kind = DADungeonKinds::TakeKind({ TEXT("3"), TEXT("warren"), TEXT("9") }, Rest);
	TestTrue(TEXT("Anywhere among them"), Kind == ADARootrotWarren::StaticClass() && Rest.Num() == 2);
	TestTrue(TEXT("And its gate"), DADungeonKinds::GateFor(Kind) == ADARootrotWarrenGate::StaticClass());
	return true;
}

#endif
