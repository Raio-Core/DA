// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"

/**
 * Saves and loads the whole living world as one world section ("DANpcSim"): every NPC record (alive or dead) with
 * its needs, inventory, coin, action, family and memories, plus the clocks that keep IDs and gossip going.
 *
 * Plain data in and out. Reading checks every value before anything is applied, so a damaged or edited section is
 * refused whole (and the persistence layer keeps its bytes untouched). Archetypes are referenced by ID only: their
 * rules always come from the current assets, so a balance change applies to saved NPCs too.
 */
namespace DANpcPersistence
{
	inline const FName SectionId = TEXT("DANpcSim");
	/**
	 * 2: same bytes as 1, but NPCs in it were spawned with their archetype's StartingItems. A version 1 save reads
	 * fine and comes back with bFromBeforeStarterItems set, so the simulation can top crafters up once.
	 * 3: the maker's marks on what NPCs carry, listed after the last NPC. Everything before that is as in 1 and 2,
	 * which still read (with no marks).
	 */
	constexpr uint32 SectionVersion = 3;

	/** Hard caps so a damaged count can't ask for huge allocations. */
	constexpr int32 MaxNpcs = 2000000;
	constexpr int32 MaxMemoriesPerNpc = 4096;
	constexpr int32 MaxRelativesPerList = 4096;

	/** Everything the section holds. */
	struct FWorldState
	{
		double SimTimeSeconds = 0.0;
		int64 NextNpcId = 1;

		// Social clocks (FDANpcSocialSystem).
		int64 NextFactId = 1;
		double PendingGossipSeconds = 0.0;
		int64 GossipTicks = 0;
		int64 LastSpeakerId = 0;

		/** In ID order, never removed. */
		TArray<FDANpcRecord> Npcs;

		/** Read from a version 1 section, written before NPCs got StartingItems at spawn. Not saved. */
		bool bFromBeforeStarterItems = false;
	};

	/** Deterministic: the same state always gives the same bytes. */
	DASIMULATION_API void Write(const FWorldState& State, TArray<uint8>& OutData);

	/** On failure OutState is untouched and OutError says why. */
	DASIMULATION_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FWorldState& OutState, FString& OutError);

	/**
	 * Checks what no single record can show: family links agree both ways and point at real NPCs, parents and
	 * spouses are consistent. Run by Read, and again by the simulation before it takes a state.
	 */
	DASIMULATION_API bool ValidateRelations(const TArray<FDANpcRecord>& Npcs, FString& OutError);
}
