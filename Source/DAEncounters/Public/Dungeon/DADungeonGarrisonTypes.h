// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/DADungeonTypes.h"
#include "DADungeonGarrisonTypes.generated.h"

class UDAItemDefinition;
struct FDALootEntry;
struct FDALootTable;

/** So many of one kind of enemy. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonEnemyCount
{
	GENERATED_BODY()

	/** An enemy or boss: a DAEnemy asset or one of the kinds built into the code. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (GetOptions = "DAEncounters.DADungeonGarrison.GetEnemyOptions"))
	FName Enemy;

	/** Each time, a number from Min to Max is picked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "20"))
	int32 Min = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "20"))
	int32 Max = 1;
};

UENUM(BlueprintType)
enum class EDADungeonPackPlace : uint8
{
	Anywhere,
	/** Plain rooms, corridors and stairs. */
	Chambers UMETA(DisplayName = "Chambers / Yards / Caves"),
	/** Rooms with burial niches. */
	Crypts UMETA(DisplayName = "Crypts / Tent Yards / Root Dens"),
};

/** Enemies that hold one room together. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonPack
{
	GENERATED_BODY()

	/** For your own reference. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	EDADungeonPackPlace Place = EDADungeonPackPlace::Anywhere;

	/** Higher = picked more often among the packs that fit a room. 0 = never. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0"))
	int32 Weight = 1;

	/** Only in rooms of at least this many cells. A 3 by 3 room has 9. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "64"))
	int32 MinRoomCells = 0;

	/** Only this many storeys or more below the first room. 0 = from the entrance down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "16"))
	int32 MinDepth = 0;

	/** May also guard rooms with a Treasure marker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bGuardsTreasure = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (TitleProperty = "Enemy"))
	TArray<FDADungeonEnemyCount> Enemies;
};

/** Enemies that join a boss fight once, when the boss is worn down this far. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonBossWave
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "1", ClampMax = "99", Units = "%"))
	float BossHealth = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (TitleProperty = "Enemy"))
	TArray<FDADungeonEnemyCount> Enemies;
};

/** The fight in the room with the Boss marker, and what it takes to bring it on. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonBossRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bBoss = true;

	/** What it is, with its health, attacks, phases and own drops, is its enemy definition. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bBoss", GetOptions = "DAEncounters.DADungeonGarrison.GetEnemyOptions"))
	FName Boss = TEXT("Boss_BarrowWight");

	/** Stand around the boss from the moment it appears. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bBoss", TitleProperty = "Enemy"))
	TArray<FDADungeonEnemyCount> Retinue;

	/** The boss appears only once this share of the other enemies is dead. 0 = no need to kill any. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bBoss", ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 KilledFirst = 0;

	/** The boss appears only once a living player is in its room. Off = it is there waiting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bBoss"))
	bool bRisesWhenEntered = false;

	/** Sent as a line of chat to everyone inside when a boss that was not there from the start appears. Empty = nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bBoss"))
	FText RisingMessage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bBoss", TitleProperty = "BossHealth"))
	TArray<FDADungeonBossWave> Waves;

	/** Off = enemies from Waves leave nothing behind, so dragging the fight out earns nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bBoss"))
	bool bWavesDropLoot = false;
};

/** One thing that may drop. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonDrop
{
	GENERATED_BODY()

	/** Weapons, armour and anything else that is worn are not offered, and never drop here: those are made by crafters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (GetOptions = "DAEncounters.DADungeonGarrison.GetDropOptions"))
	FName Item;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "1"))
	int32 Min = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "1"))
	int32 Max = 1;

	/** Each drop is rolled on its own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	float Chance = 100.f;
};

/** Changes what enemies drop in this dungeon only. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonLootRule
{
	GENERATED_BODY()

	/** None = every enemy here except the boss. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (GetOptions = "DAEncounters.DADungeonGarrison.GetEnemyOptions"))
	FName Enemy;

	/** On = only Drops, and no coin. Off = Drops come on top of what the enemy drops anywhere. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bReplace = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (TitleProperty = "Item"))
	TArray<FDADungeonDrop> Drops;
};

/** What becomes of weapons and armour in an enemy's own drops. Finished gear is made by crafters and never drops here. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonSalvage
{
	GENERATED_BODY()

	/** On = it drops as damaged salvage. Off = it does not drop at all. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bSalvage = false;

	/** Times the chance the whole item had. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bSalvage", ClampMin = "0", UIMax = "10"))
	float ChanceScale = 3.f;

	/** What a weapon turns into. None = nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bSalvage", GetOptions = "DAEncounters.DADungeonGarrison.GetDropOptions"))
	FName Weapons = TEXT("Item_BrokenWeapon");

	/** What mail and plate turn into. None = nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bSalvage", GetOptions = "DAEncounters.DADungeonGarrison.GetDropOptions"))
	FName MetalArmour = TEXT("Item_SplitMail");

	/** What leather armour turns into. None = nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bSalvage", GetOptions = "DAEncounters.DADungeonGarrison.GetDropOptions"))
	FName LeatherArmour = TEXT("Item_TornLeathers");

	/** The salvage for one piece of finished gear, or None. Clothes and trinkets leave none. */
	FName For(const UDAItemDefinition& Gear) const;

	/** Turns an entry for finished gear into its salvage. False if there is none and the entry should go. */
	bool Convert(FDALootEntry& Entry, const UDAItemDefinition& Gear) const;
};

/** Who lives in a dungeon. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonGarrisonRules
{
	GENERATED_BODY()

	/** Skeletal warriors in the chambers, crypt ghouls in the crypts, and the Barrow-Wight. */
	FDADungeonGarrisonRules();

	/** Bandits, poachers and unpaid sellswords under the Seal-Eater. They drop coin and damaged salvage. */
	static FDADungeonGarrisonRules BanditHideout();

	/** Root-touched people, root-fed curs and creeping roots around the Knot. No coin, and now and then a Rootrot core. */
	static FDADungeonGarrisonRules RootrotWarren();

	/** Off = nobody lives here, not even a boss. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bEnemies = true;

	/** Each room with an Enemies marker gets one pack that fits it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bEnemies", TitleProperty = "Name"))
	TArray<FDADungeonPack> Packs;

	/** Chance for a room with an Enemies marker to be left empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bEnemies", ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 EmptyRoomChance = 0;

	/** Chance for a room with a Treasure marker to be guarded. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bEnemies", ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 TreasureGuardChance = 50;

	/** Times the number of enemies in packs, retinue and waves. Never changes the boss. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bEnemies", ClampMin = "0", ClampMax = "5"))
	float CountScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bEnemies"))
	FDADungeonBossRules Boss;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bEnemies", TitleProperty = "Enemy"))
	TArray<FDADungeonLootRule> Loot;

	/** Off = nobody here drops coin, whatever their own table says. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bEnemies"))
	bool bCoin = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bEnemies"))
	FDADungeonSalvage Salvage;

	/** Region their deaths count for in quests and rumours. None = no region. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bEnemies"))
	FName Region;

	/**
	 * Fills the dungeon again this long after the last enemy died, once no player is inside. 0 = never. For dungeons that stand
	 * open in the level: a gate makes a new dungeon, or fills a placed one, for each party anyway.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (EditCondition = "bEnemies", ClampMin = "0", Units = "s"))
	float RefillSeconds = 0.f;
};

/** Why an enemy is there. */
enum class EDADungeonEnemyRole : uint8
{
	Pack,
	Boss,
	Retinue,
	Wave,
};

/** One enemy to put in a dungeon. */
struct DAENCOUNTERS_API FDADungeonSpawn
{
	FName Enemy;
	EDADungeonEnemyRole Role = EDADungeonEnemyRole::Pack;
	int32 Room = INDEX_NONE;
	/** On the floor, in the dungeon's own space. */
	FVector Floor = FVector::ZeroVector;
	float Yaw = 0.f;
};

/** Who stands where. Pure: the same layout, rules and seed always give the same enemies in the same places. */
struct DAENCOUNTERS_API FDADungeonGarrisonPlanner
{
	/** The packs in the rooms. No boss. */
	static TArray<FDADungeonSpawn> PlanPacks(const FDADungeonLayout& Layout, const FDADungeonGarrisonRules& Rules, uint64 Seed);

	/** The boss in the middle of the room with the Boss marker, first, and its retinue. Empty without such a room or a boss. */
	static TArray<FDADungeonSpawn> PlanBoss(const FDADungeonLayout& Layout, const FDADungeonGarrisonRules& Rules, uint64 Seed);

	/** One of the boss's waves, in the boss's room. */
	static TArray<FDADungeonSpawn> PlanWave(const FDADungeonLayout& Layout, const FDADungeonGarrisonRules& Rules, int32 Wave, uint64 Seed);

	/** Whether enough of the other enemies are dead for the boss to appear. */
	static bool KilledEnough(const FDADungeonBossRules& Rules, int32 Killed, int32 Total);

	/** The first room with a Boss marker, or INDEX_NONE. */
	static int32 FindBossRoom(const FDADungeonLayout& Layout);

	/** What an enemy drops here: its own table changed by every rule that names it, in order. */
	static FDALootTable LootFor(const FDALootTable& Own, FName Enemy, bool bBoss, const TArray<FDADungeonLootRule>& Rules);
};
