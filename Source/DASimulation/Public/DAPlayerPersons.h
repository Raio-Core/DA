// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Who a player is to NPC memory. FDAPersonRef stores a player as a number; this registry gives each player key (the
 * online-ID key saving and the market use) one number for good, so an NPC who saw someone rob, kill or help remembers
 * the same person after they reconnect or the server restarts. Numbers are never reused: the next number is saved too.
 *
 * Players with only a per-session key still get a number (so memory works for them while the server runs), but
 * their entry is not saved: their key means nothing after a restart.
 */
struct DASIMULATION_API FDAPlayerPersonRegistry
{
	/** The number for Key, assigning the next one on first sight. 0 for None. */
	int64 FindOrAssign(FName Key);

	/** The number for Key, or 0 if it has none. */
	int64 Find(FName Key) const;

	const TMap<FName, int64>& GetAll() const { return Ids; }
	int64 GetNextId() const { return NextId; }

	/** Replaces everything. Used by the loader. */
	void Reset(TMap<FName, int64>&& InIds, int64 InNextId) { Ids = MoveTemp(InIds); NextId = InNextId; }

private:
	TMap<FName, int64> Ids;
	int64 NextId = 1;
};

/** World section "DAPlayerPersons": the registry's saved keys and next number. Plain data in and out. */
namespace DAPlayerPersonPersistence
{
	inline const FName SectionId = TEXT("DAPlayerPersons");
	constexpr uint32 SectionVersion = 1;

	/** Writes the entries whose key is saved (not per-session), sorted. Deterministic. */
	DASIMULATION_API void Write(const FDAPlayerPersonRegistry& Registry, TArray<uint8>& OutData);

	/** Reads a section. On failure OutRegistry is untouched and OutError says why. */
	DASIMULATION_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAPlayerPersonRegistry& OutRegistry, FString& OutError);
}
