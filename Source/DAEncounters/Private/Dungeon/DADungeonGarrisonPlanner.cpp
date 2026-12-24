// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Dungeon/DADungeonGarrisonTypes.h"
#include "Dungeon/DADungeonKit.h"
#include "Enemies/DAEnemyLoot.h"
#include "Items/DAItemDefinition.h"
#include "Loot/DADeathDrop.h"

#define LOCTEXT_NAMESPACE "DADungeonGarrison"

namespace DADungeonGarrisonPrivate
{
	/** From the middle of a cell to the four places in it where someone may stand: clear of walls, pillars and coffins. */
	constexpr double SpotOffset = 100.0;
	/** Room around a boss in the middle of its chamber. */
	constexpr double BossSpace = 200.0;

	FDADungeonEnemyCount MakeCount(const TCHAR* Enemy, int32 Min, int32 Max)
	{
		FDADungeonEnemyCount Entry;
		Entry.Enemy = Enemy;
		Entry.Min = Min;
		Entry.Max = Max;
		return Entry;
	}

	FDADungeonPack MakePack(const TCHAR* Name, EDADungeonPackPlace Place, int32 Weight, int32 MinRoomCells, int32 MinDepth, TArray<FDADungeonEnemyCount> Enemies)
	{
		FDADungeonPack Entry;
		Entry.Name = Name;
		Entry.Place = Place;
		Entry.Weight = Weight;
		Entry.MinRoomCells = MinRoomCells;
		Entry.MinDepth = MinDepth;
		Entry.Enemies = MoveTemp(Enemies);
		return Entry;
	}

	FDADungeonDrop MakeDrop(const TCHAR* Item, int32 Min, int32 Max, float Chance)
	{
		FDADungeonDrop Entry;
		Entry.Item = Item;
		Entry.Min = Min;
		Entry.Max = Max;
		Entry.Chance = Chance;
		return Entry;
	}

	/** Enemy None = everyone but the boss. */
	FDADungeonLootRule MakeLoot(FName Enemy, TArray<FDADungeonDrop> Drops)
	{
		FDADungeonLootRule Entry;
		Entry.Enemy = Enemy;
		Entry.Drops = MoveTemp(Drops);
		return Entry;
	}

	FDADungeonBossWave MakeWave(float BossHealth, TArray<FDADungeonEnemyCount> Enemies)
	{
		FDADungeonBossWave Entry;
		Entry.BossHealth = BossHealth;
		Entry.Enemies = MoveTemp(Enemies);
		return Entry;
	}

	int32 CellsOf(const FDADungeonRoom& Room)
	{
		return Room.Kind == EDADungeonRoomKind::Stairs ? 2 : Room.Size.X * Room.Size.Y;
	}

	/** Places to stand in a room, in a random order. */
	TArray<FVector> SpotsIn(const FDADungeonRoom& Room, double ClearOfMiddle, FDADropRandom& Random)
	{
		const FVector Middle = FDADungeonKit::RoomMiddle(Room);
		const double HalfX = Room.Size.X * FDADungeonKit::CellSize * 0.5;
		const double HalfY = Room.Size.Y * FDADungeonKit::CellSize * 0.5;
		TArray<FVector> Spots;
		if (Room.Kind != EDADungeonRoomKind::Stairs)
		{
			for (int32 Y = 0; Y < Room.Size.Y; ++Y)
			{
				for (int32 X = 0; X < Room.Size.X; ++X)
				{
					const FVector Cell((Room.Cell.X + X + 0.5) * FDADungeonKit::CellSize, (Room.Cell.Y + Y + 0.5) * FDADungeonKit::CellSize, Middle.Z);
					for (const double OffsetX : { -SpotOffset, SpotOffset })
					{
						for (const double OffsetY : { -SpotOffset, SpotOffset })
						{
							const FVector Spot = Cell + FVector(OffsetX, OffsetY, 0.0);
							// Braziers and rubble stand in the corners of the room.
							const bool bCorner = CellsOf(Room) > 1 && FMath::Abs(Spot.X - Middle.X) > HalfX - SpotOffset * 1.5
								&& FMath::Abs(Spot.Y - Middle.Y) > HalfY - SpotOffset * 1.5;
							if (!bCorner && FVector::Dist2D(Spot, Middle) >= ClearOfMiddle)
							{
								Spots.Add(Spot);
							}
						}
					}
				}
			}
		}
		if (Spots.IsEmpty())
		{
			Spots.Add(Middle);
		}
		Random.Shuffle(Spots);
		return Spots;
	}

	void AddEnemies(const FDADungeonLayout& Layout, int32 Room, const TArray<FDADungeonEnemyCount>& Enemies, float CountScale, EDADungeonEnemyRole Role,
		FDADropRandom& Random, TArray<FDADungeonSpawn>& Out)
	{
		const TArray<FVector> Spots = SpotsIn(Layout.Rooms[Room], Role == EDADungeonEnemyRole::Pack ? 0.0 : BossSpace, Random);
		int32 Placed = 0;
		for (const FDADungeonEnemyCount& Entry : Enemies)
		{
			const int32 Min = FMath::Max(0, Entry.Min);
			const int32 Max = FMath::Max(Min, Entry.Max);
			const int32 Rolled = Min + static_cast<int32>(Random.NextBelow(static_cast<uint32>(Max - Min + 1)));
			const int32 Number = Entry.Enemy.IsNone() ? 0 : FMath::RoundToInt32(Rolled * FMath::Max(0.f, CountScale));
			// No more than there are places to stand.
			for (int32 Index = 0; Index < Number && Placed < Spots.Num(); ++Index)
			{
				FDADungeonSpawn& Spawn = Out.AddDefaulted_GetRef();
				Spawn.Enemy = Entry.Enemy;
				Spawn.Role = Role;
				Spawn.Room = Room;
				Spawn.Floor = Spots[Placed++];
				Spawn.Yaw = static_cast<float>(Random.NextBelow(360));
			}
		}
	}

	bool Fits(const FDADungeonPack& Pack, const FDADungeonRoom& Room, int32 Depth, bool bTreasure)
	{
		const bool bCrypt = Room.Kind == EDADungeonRoomKind::Crypt;
		const bool bPlace = Pack.Place == EDADungeonPackPlace::Anywhere || (Pack.Place == EDADungeonPackPlace::Crypts) == bCrypt;
		return bPlace && Pack.Weight > 0 && CellsOf(Room) >= Pack.MinRoomCells && Depth >= Pack.MinDepth && (!bTreasure || Pack.bGuardsTreasure);
	}

	const FDADungeonPack* PickPack(const TArray<FDADungeonPack>& Packs, const FDADungeonRoom& Room, int32 Depth, bool bTreasure, FDADropRandom& Random)
	{
		uint32 Total = 0;
		for (const FDADungeonPack& Pack : Packs)
		{
			Total += Fits(Pack, Room, Depth, bTreasure) ? static_cast<uint32>(Pack.Weight) : 0;
		}
		int64 Roll = Random.NextBelow(Total);
		for (const FDADungeonPack& Pack : Packs)
		{
			if (Fits(Pack, Room, Depth, bTreasure) && (Roll -= Pack.Weight) < 0)
			{
				return &Pack;
			}
		}
		return nullptr;
	}
}

FDADungeonGarrisonRules::FDADungeonGarrisonRules()
{
	using namespace DADungeonGarrisonPrivate;
	const TCHAR* const Warrior = TEXT("Enemy_Barrow_Warrior");
	const TCHAR* const Ghoul = TEXT("Enemy_Barrow_Ghoul");
	Packs = {
		MakePack(TEXT("Watch"), EDADungeonPackPlace::Chambers, 3, 0, 0, { MakeCount(Warrior, 2, 3) }),
		MakePack(TEXT("Shield wall"), EDADungeonPackPlace::Chambers, 2, 9, 1, { MakeCount(Warrior, 3, 5) }),
		MakePack(TEXT("Ghoul nest"), EDADungeonPackPlace::Crypts, 3, 0, 0, { MakeCount(Ghoul, 2, 4) }),
		MakePack(TEXT("Disturbed graves"), EDADungeonPackPlace::Crypts, 2, 6, 0, { MakeCount(Warrior, 1, 2), MakeCount(Ghoul, 1, 3) }),
	};
	Boss.Retinue = { MakeCount(Warrior, 2, 2) };
	Boss.RisingMessage = LOCTEXT("Rising", "Stone grinds on stone, deep in the barrow. Something has woken.");
	FDADungeonBossWave& Wave = Boss.Waves.AddDefaulted_GetRef();
	Wave.BossHealth = 50.f;
	Wave.Enemies = { MakeCount(Ghoul, 2, 3) };
}

FDADungeonGarrisonRules FDADungeonGarrisonRules::BanditHideout()
{
	using namespace DADungeonGarrisonPrivate;
	const TCHAR* const Bandit = TEXT("Enemy_Bandit");
	const TCHAR* const Brute = TEXT("Enemy_Brute");
	const TCHAR* const Poacher = TEXT("Enemy_Outlaw_EmberCrown");
	const TCHAR* const Sellsword = TEXT("Enemy_Outlaw_FreeCompanies");
	const TCHAR* const Crossbow = TEXT("Enemy_Deserter_FreeCompanies");
	const TCHAR* const Captain = TEXT("Boss_SealEater");

	FDADungeonGarrisonRules Rules;
	Rules.Packs = {
		MakePack(TEXT("Camp watch"), EDADungeonPackPlace::Chambers, 3, 0, 0, { MakeCount(Bandit, 2, 4) }),
		MakePack(TEXT("Bowmen at the fire"), EDADungeonPackPlace::Chambers, 2, 9, 0, { MakeCount(Bandit, 1, 2), MakeCount(Poacher, 1, 2) }),
		MakePack(TEXT("Roused from the tents"), EDADungeonPackPlace::Crypts, 3, 0, 0, { MakeCount(Bandit, 2, 3), MakeCount(Sellsword, 0, 1) }),
		MakePack(TEXT("Unpaid company"), EDADungeonPackPlace::Crypts, 2, 6, 0, { MakeCount(Sellsword, 1, 2), MakeCount(Crossbow, 1, 1) }),
		MakePack(TEXT("Enforcer"), EDADungeonPackPlace::Anywhere, 1, 9, 0, { MakeCount(Brute, 1, 1), MakeCount(Bandit, 1, 2) }),
	};
	Rules.TreasureGuardChance = 60;
	Rules.Boss.Boss = Captain;
	Rules.Boss.Retinue = { MakeCount(Sellsword, 1, 1), MakeCount(Crossbow, 1, 1) };
	Rules.Boss.RisingMessage = LOCTEXT("CaptainRising", "A horn sounds over the palisade. The captain has heard enough.");
	Rules.Boss.Waves = { MakeWave(50.f, { MakeCount(Bandit, 2, 3) }) };
	Rules.Loot = {
		MakeLoot(NAME_None, { MakeDrop(TEXT("Item_BrokenWeapon"), 1, 1, 20.f), MakeDrop(TEXT("Item_TornLeathers"), 1, 1, 12.f) }),
		MakeLoot(Captain, { MakeDrop(TEXT("Item_BrokenWeapon"), 1, 2, 100.f), MakeDrop(TEXT("Item_SplitMail"), 1, 2, 100.f) }),
	};
	Rules.Salvage.bSalvage = true;
	return Rules;
}

FDADungeonGarrisonRules FDADungeonGarrisonRules::RootrotWarren()
{
	using namespace DADungeonGarrisonPrivate;
	const TCHAR* const Wretch = TEXT("Enemy_Rootrot_Wretch");
	const TCHAR* const Husk = TEXT("Enemy_Rootrot_Husk");
	const TCHAR* const Cur = TEXT("Enemy_Rootrot_Cur");
	const TCHAR* const Runner = TEXT("Enemy_Rootrot_Runner");
	const TCHAR* const Rejoined = TEXT("Enemy_Rootrot_Rejoined");
	const TCHAR* const Knot = TEXT("Boss_GraftKnot");
	const TCHAR* const Core = TEXT("Item_RootrotCore");

	FDADungeonGarrisonRules Rules;
	Rules.Packs = {
		MakePack(TEXT("Driven out"), EDADungeonPackPlace::Chambers, 3, 0, 0, { MakeCount(Wretch, 2, 4) }),
		MakePack(TEXT("Curs"), EDADungeonPackPlace::Chambers, 2, 0, 0, { MakeCount(Cur, 2, 4) }),
		MakePack(TEXT("Creeping roots"), EDADungeonPackPlace::Crypts, 3, 0, 0, { MakeCount(Runner, 2, 3) }),
		MakePack(TEXT("Taken"), EDADungeonPackPlace::Crypts, 2, 0, 1, { MakeCount(Husk, 1, 2), MakeCount(Wretch, 1, 2) }),
		MakePack(TEXT("Rejoined"), EDADungeonPackPlace::Anywhere, 2, 9, 2, { MakeCount(Rejoined, 1, 1), MakeCount(Runner, 0, 1) }),
	};
	Rules.Boss.Boss = Knot;
	Rules.Boss.Retinue = { MakeCount(Runner, 2, 2) };
	Rules.Boss.RisingMessage = LOCTEXT("KnotRising", "The roots in the walls draw tight, all of them, all at once.");
	Rules.Boss.Waves = { MakeWave(60.f, { MakeCount(Cur, 2, 3) }), MakeWave(30.f, { MakeCount(Wretch, 2, 3) }) };
	Rules.Loot = {
		MakeLoot(NAME_None, { MakeDrop(Core, 1, 1, 2.f) }),
		MakeLoot(Husk, { MakeDrop(Core, 1, 1, 6.f) }),
		MakeLoot(Rejoined, { MakeDrop(Core, 1, 1, 15.f) }),
		MakeLoot(Knot, { MakeDrop(Core, 1, 2, 100.f) }),
	};
	Rules.bCoin = false;
	Rules.Salvage.bSalvage = true;
	Rules.Salvage.ChanceScale = 1.f;
	return Rules;
}

FName FDADungeonSalvage::For(const UDAItemDefinition& Gear) const
{
	if (!bSalvage)
	{
		return NAME_None;
	}
	if (Gear.bIsWeapon)
	{
		return Weapons;
	}
	switch (Gear.ArmourClass)
	{
	case EDAArmourClass::Mail:
	case EDAArmourClass::Plate:
		return MetalArmour;
	case EDAArmourClass::Leather:
		return LeatherArmour;
	default:
		return NAME_None;
	}
}

bool FDADungeonSalvage::Convert(FDALootEntry& Entry, const UDAItemDefinition& Gear) const
{
	const FName Id = For(Gear);
	if (Id.IsNone())
	{
		return false;
	}
	Entry.Item = FDAItemAmount(Id, Entry.Item.Count);
	Entry.ChanceBasisPoints = FMath::Clamp(FMath::RoundToInt32(Entry.ChanceBasisPoints * FMath::Max(0.f, ChanceScale)), 0, 10000);
	return true;
}

int32 FDADungeonGarrisonPlanner::FindBossRoom(const FDADungeonLayout& Layout)
{
	const FDADungeonMarker* Marker = Layout.Markers.FindByPredicate([](const FDADungeonMarker& Entry) { return Entry.Kind == EDADungeonMarkerKind::Boss; });
	return Marker && Layout.Rooms.IsValidIndex(Marker->Room) ? Marker->Room : INDEX_NONE;
}

TArray<FDADungeonSpawn> FDADungeonGarrisonPlanner::PlanPacks(const FDADungeonLayout& Layout, const FDADungeonGarrisonRules& Rules, uint64 Seed)
{
	using namespace DADungeonGarrisonPrivate;
	TArray<FDADungeonSpawn> Spawns;
	if (!Rules.bEnemies)
	{
		return Spawns;
	}
	TSet<int32> Done;
	for (const FDADungeonMarker& Marker : Layout.Markers)
	{
		const bool bTreasure = Marker.Kind == EDADungeonMarkerKind::Treasure;
		if ((!bTreasure && Marker.Kind != EDADungeonMarkerKind::Enemies) || !Layout.Rooms.IsValidIndex(Marker.Room) || Done.Contains(Marker.Room))
		{
			continue;
		}
		// Its own numbers for each room, so changing one pack does not move everyone in the rooms after it.
		FDADropRandom Random(Seed ^ (static_cast<uint64>(Marker.Room + 1) * 0x9E3779B97F4A7C15ull));
		const int32 Chance = bTreasure ? Rules.TreasureGuardChance : 100 - Rules.EmptyRoomChance;
		if (static_cast<int32>(Random.NextBelow(100)) >= Chance)
		{
			continue;
		}
		const FDADungeonRoom& Room = Layout.Rooms[Marker.Room];
		if (const FDADungeonPack* Pack = PickPack(Rules.Packs, Room, Layout.Rooms[0].Cell.Z - Room.Cell.Z, bTreasure, Random))
		{
			Done.Add(Marker.Room);
			AddEnemies(Layout, Marker.Room, Pack->Enemies, Rules.CountScale, EDADungeonEnemyRole::Pack, Random, Spawns);
		}
	}
	return Spawns;
}

TArray<FDADungeonSpawn> FDADungeonGarrisonPlanner::PlanBoss(const FDADungeonLayout& Layout, const FDADungeonGarrisonRules& Rules, uint64 Seed)
{
	using namespace DADungeonGarrisonPrivate;
	TArray<FDADungeonSpawn> Spawns;
	const int32 Room = FindBossRoom(Layout);
	if (!Rules.bEnemies || !Rules.Boss.bBoss || Rules.Boss.Boss.IsNone() || Room == INDEX_NONE)
	{
		return Spawns;
	}
	FDADropRandom Random(Seed ^ 0xBF58476D1CE4E5B9ull);
	FDADungeonSpawn& Boss = Spawns.AddDefaulted_GetRef();
	Boss.Enemy = Rules.Boss.Boss;
	Boss.Role = EDADungeonEnemyRole::Boss;
	Boss.Room = Room;
	Boss.Floor = FDADungeonKit::RoomMiddle(Layout.Rooms[Room]);
	Boss.Yaw = static_cast<float>(Random.NextBelow(4) * 90);
	AddEnemies(Layout, Room, Rules.Boss.Retinue, Rules.CountScale, EDADungeonEnemyRole::Retinue, Random, Spawns);
	return Spawns;
}

TArray<FDADungeonSpawn> FDADungeonGarrisonPlanner::PlanWave(const FDADungeonLayout& Layout, const FDADungeonGarrisonRules& Rules, int32 Wave, uint64 Seed)
{
	TArray<FDADungeonSpawn> Spawns;
	const int32 Room = FindBossRoom(Layout);
	if (Room != INDEX_NONE && Rules.Boss.Waves.IsValidIndex(Wave))
	{
		FDADropRandom Random(Seed ^ (static_cast<uint64>(Wave + 1) * 0x94D049BB133111EBull));
		DADungeonGarrisonPrivate::AddEnemies(Layout, Room, Rules.Boss.Waves[Wave].Enemies, Rules.CountScale, EDADungeonEnemyRole::Wave, Random, Spawns);
	}
	return Spawns;
}

bool FDADungeonGarrisonPlanner::KilledEnough(const FDADungeonBossRules& Rules, int32 Killed, int32 Total)
{
	return Killed * 100 >= Total * FMath::Clamp(Rules.KilledFirst, 0, 100);
}

FDALootTable FDADungeonGarrisonPlanner::LootFor(const FDALootTable& Own, FName Enemy, bool bBoss, const TArray<FDADungeonLootRule>& Rules)
{
	FDALootTable Table = Own;
	for (const FDADungeonLootRule& Rule : Rules)
	{
		if (Rule.Enemy.IsNone() ? bBoss : Rule.Enemy != Enemy)
		{
			continue;
		}
		if (Rule.bReplace)
		{
			Table = FDALootTable();
		}
		for (const FDADungeonDrop& Drop : Rule.Drops)
		{
			if (Drop.Item.IsNone())
			{
				continue;
			}
			FDALootEntry& Entry = Table.Entries.AddDefaulted_GetRef();
			Entry.Item = FDAItemAmount(Drop.Item, FMath::Max(1, Drop.Min));
			Entry.MaxCount = FMath::Max(Entry.Item.Count, Drop.Max);
			Entry.ChanceBasisPoints = FMath::Clamp(FMath::RoundToInt32(Drop.Chance * 100.f), 0, 10000);
		}
	}
	return Table;
}

#undef LOCTEXT_NAMESPACE
