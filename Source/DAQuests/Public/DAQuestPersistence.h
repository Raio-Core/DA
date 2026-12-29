// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAQuestTypes.h"
#include "DANpcTypes.h"

/**
 * Saves and loads quest state as world and player sections:
 *   - World ("DAQuests"): every offered quest on every region's board, plus the next quest ID.
 *   - Player ("DAQuestLog"): the player's active quests, keyed by their online unique ID.
 *
 * Plain data in and out. Reading checks every value before anything is applied. Quests reference NPCs and items
 * by ID only: their rules always come from the current assets.
 */
namespace DAQuestPersistence
{
	inline const FName WorldSectionId = TEXT("DAQuests");
	inline const FName PlayerSectionId = TEXT("DAQuestLog");
	/** 2 added escort destinations, 3 whether an escort has set off. Older sections still load. */
	/** 4 allows village plight quests (EDAQuestReason::Plight); the layout is unchanged, so versions 1 to 3 still load. */
	constexpr uint32 SectionVersion = 4;

	/** Hard caps so a damaged count can't ask for huge allocations. */
	constexpr int32 MaxRegions = 100000;
	constexpr int32 MaxQuestsPerRegion = 100000;
	constexpr int32 MaxQuestsPerPlayer = 100000;

	/** Everything the world section holds. */
	struct FWorldState
	{
		int64 NextQuestId = 1;

		/** All offered quests, grouped by region. */
		TMap<FName, TArray<FDAQuest>> Boards;
	};

	/** Everything a player section holds. */
	struct FPlayerState
	{
		/** Active quests this player has accepted but not completed or failed, in the order they took them. */
		TArray<FDAQuest> Quests;
	};

	/** Deterministic: the same state always gives the same bytes. */
	DAQUESTS_API void WriteWorld(const FWorldState& State, TArray<uint8>& OutData);

	/** On failure OutState is untouched and OutError says why. */
	DAQUESTS_API bool ReadWorld(uint32 SavedVersion, const TArray<uint8>& Data, FWorldState& OutState, FString& OutError);

	/** Writes one player's active quests. */
	DAQUESTS_API void WritePlayer(const FPlayerState& State, TArray<uint8>& OutData);

	/** Reads one player's active quests. On failure OutState is untouched and OutError says why. */
	DAQUESTS_API bool ReadPlayer(uint32 SavedVersion, const TArray<uint8>& Data, FPlayerState& OutState, FString& OutError);
}
