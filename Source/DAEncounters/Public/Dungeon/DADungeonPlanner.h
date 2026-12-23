// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/DADungeonTypes.h"
#include "DADungeonPlanner.generated.h"

/** What a generated dungeon is made of. The defaults are a barrow. */
USTRUCT(BlueprintType)
struct DAENCOUNTERS_API FDADungeonRules
{
	GENERATED_BODY()

	/** Rooms on the way from the entrance to the last crypt, both included. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "2", ClampMax = "16"))
	int32 MainRooms = 6;

	/** Dead-end crypts off the main way, each with a Treasure marker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "8"))
	int32 SideRooms = 3;

	/** Flights of stairs down on the main way, one storey each. At most one between two rooms. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "8"))
	int32 StairFlights = 2;

	/** Longest corridor, in cells of 4 m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "1", ClampMax = "8"))
	int32 MaxCorridor = 3;

	/** Cells along each side of a room on the main way. The size of each room is picked between the two. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "1", ClampMax = "8"))
	int32 MinRoomSize = 2;

	/** See MinRoomSize. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "1", ClampMax = "8"))
	int32 MaxRoomSize = 4;

	/** Cells along each side of the last room, with the Boss marker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "1", ClampMax = "8"))
	int32 BossRoomSize = 5;

	/** Cells along each side of a side room, at most. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "1", ClampMax = "8"))
	int32 MaxSideRoomSize = 3;

	/** Chance for a room on the main way to be a crypt and not a chamber. The last is always a crypt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon", meta = (ClampMin = "0", ClampMax = "100", Units = "%"))
	int32 CryptChance = 50;

	/** Leave a doorway in the first room's back wall that leads out of the dungeon. Off = no way out until a gate is placed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dungeon")
	bool bOpenEntrance = false;

	/** Wide yards close together, all on one level. */
	static FDADungeonRules BanditHideout();

	/** Many small caves on winding tunnels that go down three storeys. */
	static FDADungeonRules RootrotWarren();
};

/** Lays out a dungeon. The same seed and rules always give the same layout. */
struct DAENCOUNTERS_API FDADungeonPlanner
{
	static FDADungeonLayout Plan(int32 Seed, const FDADungeonRules& Rules);
};
