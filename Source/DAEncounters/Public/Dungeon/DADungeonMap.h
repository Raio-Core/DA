// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/DADungeonTypes.h"

/** The next stretch of a walk through a dungeon. In the dungeon's own space. */
struct DAENCOUNTERS_API FDADungeonStep
{
	/** Walk straight at this. The goal itself once both ends are in one cell. */
	FVector Next = FVector::ZeroVector;
	/** The whole walk, in cm. */
	double Length = 0.0;
};

/**
 * Which cells of a built dungeon join up, so that enemies notice and chase through doorways and not through rock. Dungeons are
 * built while the game runs, where there is no nav mesh. Pure: no world. Rooms never share a column, so a column says where
 * something is whatever its height.
 */
struct DAENCOUNTERS_API FDADungeonMap
{
	/** For a layout FDADungeonKit::Validate accepts. Coffins, pillars, tents and other solid furniture among Placements are walked around. */
	void Build(const FDADungeonLayout& Layout, const TArray<FDADungeonPlacement>& Placements);
	void Reset() { Cells.Reset(); }

	/** The room at a place, or INDEX_NONE if it is outside every room. */
	int32 FindRoom(const FVector& Place) const;

	/** False if either end is outside or there is no way between them. */
	bool FindWay(const FVector& From, const FVector& To, FDADungeonStep& OutStep) const;

private:
	struct FCell
	{
		int32 Room = INDEX_NONE;
		/** One bit for each side someone can walk through. */
		uint8 Open = 0;
		/** Something stands in the middle: fine to start or end in, not to walk across. */
		bool bBlocked = false;
	};

	static FIntPoint ColumnAt(const FVector& Place);

	TMap<FIntPoint, FCell> Cells;
};
