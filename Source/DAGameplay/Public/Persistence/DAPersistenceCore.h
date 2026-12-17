// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Persistence/DASaveCodec.h"
#include "Persistence/DASaveStore.h"

/** What happened when the server read its saved world at start. */
struct DAGAMEPLAY_API FDAPersistenceStartup
{
	/** False means persistence must stay blocked: markets closed, nothing written. Error says why. */
	bool bOk = false;
	FString Error;

	/** True if a checkpoint was found (false on a first start). */
	bool bFoundCheckpoint = false;
	/** Which copy the checkpoint came from. Anything but Primary means the main file was damaged. */
	EDASaveCopy CheckpointCopy = EDASaveCopy::Primary;

	/** The checkpoint as read (empty on a first start). */
	FDAWorldSaveRecord World;

	/** Player files that were older than the checkpoint and were rewritten from it. */
	int32 PlayerFilesRepaired = 0;

	TArray<FString> Warnings;
};

/**
 * The save logic with no engine world: checkpoint reading and recovery, player loading, and checkpoint writing.
 * UDAPersistenceSubsystem drives it from game events; tests drive it directly.
 *
 * Layout in the store:
 *   World/Checkpoint   every market, every online player, players logged out since the last checkpoint, world sections
 *   Players/<key>      each player's latest record, written right after the checkpoint that contains it
 *
 * Rules that keep coin and items from being duplicated or lost:
 *  - The checkpoint is the one atomic commit point. Player files are only written after it succeeds, with the
 *    checkpoint's revision, so a player file is never newer than the newest checkpoint.
 *  - On start, any player file older than the checkpoint is rewritten from the checkpoint (a crash between the two).
 *  - A player file NEWER than the checkpoint means the newest checkpoint was lost. Markets from the older one would
 *    not match those players' bags, so start is refused until an operator restores the checkpoint.
 *  - Records from a newer build are refused and never overwritten.
 *  - Keys that are not stable across restarts (per-session fallback IDs) are never written.
 *  - There is deliberately no "save one player now" call: a player file written outside a checkpoint could hold
 *    coin that the checkpointed market also holds in escrow.
 */
class DAGAMEPLAY_API FDAPersistenceCore
{
public:
	static constexpr const TCHAR* WorldCategory = TEXT("World");
	static constexpr const TCHAR* PlayerCategory = TEXT("Players");
	static constexpr const TCHAR* CheckpointKey = TEXT("Checkpoint");

	explicit FDAPersistenceCore(TSharedRef<IDASaveStore> InStore);

	FDASaveCodec& GetCodec() { return Codec; }
	const IDASaveStore& GetStore() const { return *Store; }

	/** Replaces the clock (Unix milliseconds) for tests. */
	void SetClock(TFunction<int64()> InNowUnixMs) { NowUnixMs = MoveTemp(InNowUnixMs); }

	/** True if Key may be saved: not empty, not a per-session fallback ID, and storable as a key. */
	static bool IsPersistablePlayerKey(const FString& Key);

	// ---- Start ----

	/** Reads the checkpoint, checks player files against it and repairs stale ones. Call once, before trading opens. */
	FDAPersistenceStartup Startup();

	// ---- Players ----

	/**
	 * The newest saved record for a player: staged (logged out since the last checkpoint) first, then the player
	 * file (main copy, then .tmp, then .bak, newest valid revision wins). NotFound means a new player.
	 * Anything other than Success or NotFound means the saved data must not be touched: don't save this player.
	 */
	EDASaveLoadResult LoadPlayer(const FString& Key, FDAPlayerSaveRecord& OutRecord, FString& OutError) const;

	/** Holds a logged-out player's record until the next checkpoint writes it. Refuses non-persistable keys. */
	bool StageLoggedOutPlayer(const FDAPlayerSaveRecord& Record);

	bool HasStagedPlayer(const FString& Key) const { return StagedPlayers.Contains(Key); }
	int32 NumStagedPlayers() const { return StagedPlayers.Num(); }

	/** Drops a staged record once the player is online again; their live state will be captured instead. */
	void UnstagePlayer(const FString& Key) { StagedPlayers.Remove(Key); }

	// ---- Saving ----

	struct FCheckpointResult
	{
		EDASaveLoadResult Result = EDASaveLoadResult::Success;
		FString Error;
		int64 Revision = 0;
		int32 PlayersWritten = 0;
		/** Records refused because their key is not persistable. */
		int32 PlayersRefused = 0;
		/** Player files that failed after the checkpoint committed. They stay staged and go into the next one. */
		int32 PlayerFileFailures = 0;
	};

	/**
	 * Writes one checkpoint holding Markets, OnlinePlayers, every staged player and Sections, then each player's
	 * own file. On failure nothing is lost: staged players stay staged and the previous checkpoint is untouched.
	 */
	FCheckpointResult WriteCheckpoint(const TArray<FDAMarketSaveRecord>& Markets, const TArray<FDAPlayerSaveRecord>& OnlinePlayers, const TArray<FDASaveSection>& Sections);

	int64 GetLastRevision() const { return LastRevision; }

private:
	enum class EReadOutcome : uint8 { Found, NotFound, Refused, Damaged };

	EReadOutcome ReadBestWorld(FDAWorldSaveRecord& OutWorld, EDASaveCopy& OutCopy, FString& OutError, TArray<FString>& OutWarnings) const;
	EReadOutcome ReadBestPlayer(const FString& Key, FDAPlayerSaveRecord& OutRecord, FString& OutError, EDASaveLoadResult& OutResult) const;

	int64 NextRevision() const;

	TSharedRef<IDASaveStore> Store;
	FDASaveCodec Codec;
	TFunction<int64()> NowUnixMs;
	TMap<FString, FDAPlayerSaveRecord> StagedPlayers;
	int64 LastRevision = 0;
};
