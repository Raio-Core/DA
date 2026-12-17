// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Persistence/DAPersistenceCore.h"
#include "Misc/DateTime.h"
#include "Persistence/DAMarketConservation.h"
#include "Persistence/DAPersistenceRules.h"

namespace DAPersistenceCorePrivate
{
	const EDASaveCopy CopiesInOrder[] = { EDASaveCopy::Primary, EDASaveCopy::Temp, EDASaveCopy::Backup };

	const TCHAR* CopyName(EDASaveCopy Copy)
	{
		switch (Copy)
		{
		case EDASaveCopy::Temp: return TEXT("temp");
		case EDASaveCopy::Backup: return TEXT("backup");
		case EDASaveCopy::Primary:
		default: return TEXT("main");
		}
	}

	/** Refusals that must stop a fallback to an older copy: the data is fine, this build just can't read it. */
	bool IsRefusal(EDASaveLoadResult Result)
	{
		return Result == EDASaveLoadResult::VersionTooNew || Result == EDASaveLoadResult::NoMigration;
	}

	int64 DefaultNowUnixMs()
	{
		const FDateTime Now = FDateTime::UtcNow();
		return (Now - FDateTime(1970, 1, 1)).GetTicks() / ETimespan::TicksPerMillisecond;
	}
}

FDAPersistenceCore::FDAPersistenceCore(TSharedRef<IDASaveStore> InStore)
	: Store(MoveTemp(InStore))
	, NowUnixMs(&DAPersistenceCorePrivate::DefaultNowUnixMs)
{
}

bool FDAPersistenceCore::IsPersistablePlayerKey(const FString& Key)
{
	return !Key.IsEmpty() && Key.Len() < NAME_SIZE && !Key.StartsWith(FDATraderId::SessionKeyPrefix, ESearchCase::IgnoreCase)
		&& !FDAFileSaveStore::EncodeKey(Key).IsEmpty();
}

int64 FDAPersistenceCore::NextRevision() const
{
	// The clock keeps revisions rising even if the last checkpoint is lost; +1 keeps them rising if the clock steps back.
	return FMath::Max(LastRevision + 1, NowUnixMs ? NowUnixMs() : 0);
}

// ---- Reading ----

FDAPersistenceCore::EReadOutcome FDAPersistenceCore::ReadBestWorld(FDAWorldSaveRecord& OutWorld, EDASaveCopy& OutCopy, FString& OutError, TArray<FString>& OutWarnings) const
{
	using namespace DAPersistenceCorePrivate;

	bool bAnyCopy = false;
	bool bHave = false;
	for (const EDASaveCopy Copy : CopiesInOrder)
	{
		TArray<uint8> Bytes;
		FString Error;
		const EDASaveLoadResult ReadResult = Store->Read(WorldCategory, CheckpointKey, Copy, Bytes, Error);
		if (ReadResult == EDASaveLoadResult::NotFound)
		{
			continue;
		}
		bAnyCopy = true;
		if (ReadResult != EDASaveLoadResult::Success)
		{
			OutWarnings.Add(FString::Printf(TEXT("checkpoint %s copy unreadable: %s"), CopyName(Copy), *Error));
			continue;
		}

		FDAWorldSaveRecord Candidate;
		const EDASaveLoadResult DecodeResult = Codec.DecodeWorld(Bytes, Candidate, Error);
		if (IsRefusal(DecodeResult))
		{
			OutError = FString::Printf(TEXT("checkpoint %s copy can't be used by this build (%s): %s"), CopyName(Copy), LexToString(DecodeResult), *Error);
			return EReadOutcome::Refused;
		}
		if (DecodeResult != EDASaveLoadResult::Success)
		{
			OutWarnings.Add(FString::Printf(TEXT("checkpoint %s copy is damaged (%s): %s"), CopyName(Copy), LexToString(DecodeResult), *Error));
			continue;
		}
		if (!bHave || Candidate.Revision > OutWorld.Revision)
		{
			OutWorld = MoveTemp(Candidate);
			OutCopy = Copy;
			bHave = true;
		}
	}
	if (bHave)
	{
		return EReadOutcome::Found;
	}
	if (bAnyCopy)
	{
		OutError = TEXT("every copy of the checkpoint is damaged");
		return EReadOutcome::Damaged;
	}
	return EReadOutcome::NotFound;
}

FDAPersistenceCore::EReadOutcome FDAPersistenceCore::ReadBestPlayer(const FString& Key, FDAPlayerSaveRecord& OutRecord, FString& OutError, EDASaveLoadResult& OutResult) const
{
	using namespace DAPersistenceCorePrivate;

	bool bAnyCopy = false;
	bool bHave = false;
	for (const EDASaveCopy Copy : CopiesInOrder)
	{
		TArray<uint8> Bytes;
		FString Error;
		const EDASaveLoadResult ReadResult = Store->Read(PlayerCategory, Key, Copy, Bytes, Error);
		if (ReadResult == EDASaveLoadResult::NotFound)
		{
			continue;
		}
		bAnyCopy = true;
		if (ReadResult != EDASaveLoadResult::Success)
		{
			OutResult = ReadResult;
			OutError = Error;
			continue;
		}

		FDAPlayerSaveRecord Candidate;
		EDASaveLoadResult DecodeResult = Codec.DecodePlayer(Bytes, Candidate, Error);
		if (IsRefusal(DecodeResult))
		{
			OutResult = DecodeResult;
			OutError = FString::Printf(TEXT("%s copy: %s"), CopyName(Copy), *Error);
			return EReadOutcome::Refused;
		}
		if (DecodeResult == EDASaveLoadResult::Success && !FDAPersistenceRules::ValidatePlayerRecord(Candidate, Key, &Error))
		{
			DecodeResult = EDASaveLoadResult::BadData;
		}
		if (DecodeResult != EDASaveLoadResult::Success)
		{
			OutResult = DecodeResult;
			OutError = FString::Printf(TEXT("%s copy: %s"), CopyName(Copy), *Error);
			continue;
		}
		if (!bHave || Candidate.Revision > OutRecord.Revision)
		{
			OutRecord = MoveTemp(Candidate);
			bHave = true;
		}
	}
	if (bHave)
	{
		OutResult = EDASaveLoadResult::Success;
		return EReadOutcome::Found;
	}
	if (bAnyCopy)
	{
		return EReadOutcome::Damaged;
	}
	OutResult = EDASaveLoadResult::NotFound;
	return EReadOutcome::NotFound;
}

// ---- Start ----

FDAPersistenceStartup FDAPersistenceCore::Startup()
{
	FDAPersistenceStartup Report;

	FString Error;
	const EReadOutcome WorldOutcome = ReadBestWorld(Report.World, Report.CheckpointCopy, Error, Report.Warnings);
	if (WorldOutcome == EReadOutcome::Refused || WorldOutcome == EReadOutcome::Damaged)
	{
		Report.Error = Error;
		return Report;
	}
	Report.bFoundCheckpoint = WorldOutcome == EReadOutcome::Found;
	if (Report.bFoundCheckpoint && Report.CheckpointCopy != EDASaveCopy::Primary)
	{
		Report.Warnings.Add(FString::Printf(TEXT("checkpoint loaded from its %s copy"), DAPersistenceCorePrivate::CopyName(Report.CheckpointCopy)));
	}
	const int64 CheckpointRevision = Report.bFoundCheckpoint ? Report.World.Revision : 0;

	// Players inside the checkpoint must be valid and keyed by stable IDs.
	TSet<FString> CheckpointPlayers;
	for (const FDAPlayerSaveRecord& Player : Report.World.Players)
	{
		FString PlayerError;
		if (!IsPersistablePlayerKey(Player.PlayerKey) || !FDAPersistenceRules::ValidatePlayerRecord(Player, Player.PlayerKey, &PlayerError) || CheckpointPlayers.Contains(Player.PlayerKey))
		{
			Report.Error = FString::Printf(TEXT("checkpoint holds a bad or repeated player record '%s' %s"), *Player.PlayerKey, *PlayerError);
			return Report;
		}
		CheckpointPlayers.Add(Player.PlayerKey);
	}

	// Every player file must be no newer than the checkpoint. Those older than their copy in the checkpoint are repaired.
	TArray<FString> Keys;
	if (!Store->ListKeys(PlayerCategory, Keys))
	{
		Report.Error = TEXT("could not list player files");
		return Report;
	}
	int64 NewestRevision = CheckpointRevision;
	for (const FString& Key : Keys)
	{
		FDAPlayerSaveRecord FileRecord;
		FString PlayerError;
		EDASaveLoadResult PlayerResult = EDASaveLoadResult::NotFound;
		const EReadOutcome Outcome = ReadBestPlayer(Key, FileRecord, PlayerError, PlayerResult);
		if (Outcome == EReadOutcome::Found)
		{
			NewestRevision = FMath::Max(NewestRevision, FileRecord.Revision);
			if (FileRecord.Revision > CheckpointRevision)
			{
				Report.Error = FString::Printf(TEXT("player file '%s' (revision %lld) is newer than the checkpoint (revision %lld): the newest checkpoint is missing. Restore it before starting; markets stay closed until then."),
					*Key, FileRecord.Revision, CheckpointRevision);
				return Report;
			}
		}
		else if (!CheckpointPlayers.Contains(Key))
		{
			// Not repairable from the checkpoint. That player is refused at login, nothing else is affected.
			Report.Warnings.Add(FString::Printf(TEXT("player file '%s' can't be used (%s): %s"), *Key, LexToString(PlayerResult), *PlayerError));
		}
		else if (Outcome == EReadOutcome::Refused)
		{
			Report.Error = FString::Printf(TEXT("player file '%s' is from a newer build: %s"), *Key, *PlayerError);
			return Report;
		}
	}
	LastRevision = NewestRevision;

	for (const FDAPlayerSaveRecord& Player : Report.World.Players)
	{
		FDAPlayerSaveRecord FileRecord;
		FString PlayerError;
		EDASaveLoadResult PlayerResult = EDASaveLoadResult::NotFound;
		const EReadOutcome Outcome = ReadBestPlayer(Player.PlayerKey, FileRecord, PlayerError, PlayerResult);
		const bool bStale = Outcome != EReadOutcome::Found || FileRecord.Revision < Player.Revision;
		if (!bStale)
		{
			continue;
		}
		FString WriteError;
		const TArray<uint8> Bytes = Codec.EncodePlayer(Player);
		if (Store->Write(PlayerCategory, Player.PlayerKey, Bytes, WriteError) != EDASaveLoadResult::Success)
		{
			// The checkpoint still holds them; stage so the next checkpoint carries them again.
			StagedPlayers.Add(Player.PlayerKey, Player);
			Report.Warnings.Add(FString::Printf(TEXT("could not repair player file '%s': %s"), *Player.PlayerKey, *WriteError));
			continue;
		}
		++Report.PlayerFilesRepaired;
	}

	Report.bOk = true;
	return Report;
}

// ---- Players ----

EDASaveLoadResult FDAPersistenceCore::LoadPlayer(const FString& Key, FDAPlayerSaveRecord& OutRecord, FString& OutError) const
{
	if (!IsPersistablePlayerKey(Key))
	{
		OutError = FString::Printf(TEXT("'%s' is not a persistable player key"), *Key);
		return EDASaveLoadResult::BadData;
	}
	if (const FDAPlayerSaveRecord* Staged = StagedPlayers.Find(Key))
	{
		OutRecord = *Staged;
		return EDASaveLoadResult::Success;
	}
	EDASaveLoadResult Result = EDASaveLoadResult::NotFound;
	ReadBestPlayer(Key, OutRecord, OutError, Result);
	return Result;
}

bool FDAPersistenceCore::StageLoggedOutPlayer(const FDAPlayerSaveRecord& Record)
{
	if (!IsPersistablePlayerKey(Record.PlayerKey))
	{
		return false;
	}
	StagedPlayers.Add(Record.PlayerKey, Record);
	return true;
}

// ---- Saving ----

FDAPersistenceCore::FCheckpointResult FDAPersistenceCore::WriteCheckpoint(const TArray<FDAMarketSaveRecord>& Markets, const TArray<FDAPlayerSaveRecord>& OnlinePlayers, const TArray<FDASaveSection>& Sections)
{
	FCheckpointResult Result;

	for (const FDAMarketSaveRecord& Market : Markets)
	{
		FString LedgerError;
		if (!FDAMarketConservation::VerifyRecord(Market, &LedgerError))
		{
			Result.Result = EDASaveLoadResult::BadData;
			Result.Error = FString::Printf(TEXT("market %s does not balance: %s"), *Market.RegionId.ToString(), *LedgerError);
			return Result;
		}
	}

	// Staged first, then online players override by key (someone who logged back in is captured live).
	TMap<FString, int32> IndexByKey;
	FDAWorldSaveRecord World;
	auto AddPlayer = [&](const FDAPlayerSaveRecord& Player)
	{
		if (!IsPersistablePlayerKey(Player.PlayerKey))
		{
			++Result.PlayersRefused;
			return;
		}
		if (const int32* Existing = IndexByKey.Find(Player.PlayerKey))
		{
			World.Players[*Existing] = Player;
			return;
		}
		IndexByKey.Add(Player.PlayerKey, World.Players.Add(Player));
	};
	for (const TPair<FString, FDAPlayerSaveRecord>& Pair : StagedPlayers)
	{
		AddPlayer(Pair.Value);
	}
	for (const FDAPlayerSaveRecord& Player : OnlinePlayers)
	{
		AddPlayer(Player);
	}
	World.Players.Sort([](const FDAPlayerSaveRecord& A, const FDAPlayerSaveRecord& B) { return A.PlayerKey.Compare(B.PlayerKey, ESearchCase::CaseSensitive) < 0; });

	const int64 Revision = NextRevision();
	const int64 SavedAt = (NowUnixMs ? NowUnixMs() : 0) / 1000;
	World.Revision = Revision;
	World.SavedAtUnixSeconds = SavedAt;
	World.Markets = Markets;
	World.Sections = Sections;
	for (FDAPlayerSaveRecord& Player : World.Players)
	{
		Player.Revision = Revision;
		Player.SavedAtUnixSeconds = SavedAt;
	}

	const TArray<uint8> Bytes = Codec.EncodeWorld(World);
	Result.Result = Store->Write(WorldCategory, CheckpointKey, Bytes, Result.Error);
	if (Result.Result != EDASaveLoadResult::Success)
	{
		return Result;
	}
	LastRevision = Revision;
	Result.Revision = Revision;

	// Committed. Now each player's own file; failures stay staged so the next checkpoint carries them.
	for (const FDAPlayerSaveRecord& Player : World.Players)
	{
		FString FileError;
		if (Store->Write(PlayerCategory, Player.PlayerKey, Codec.EncodePlayer(Player), FileError) == EDASaveLoadResult::Success)
		{
			++Result.PlayersWritten;
			StagedPlayers.Remove(Player.PlayerKey);
		}
		else
		{
			++Result.PlayerFileFailures;
			if (StagedPlayers.Contains(Player.PlayerKey) || !OnlinePlayers.ContainsByPredicate([&Player](const FDAPlayerSaveRecord& Online) { return Online.PlayerKey == Player.PlayerKey; }))
			{
				StagedPlayers.Add(Player.PlayerKey, Player);
			}
			if (Result.Error.IsEmpty())
			{
				Result.Error = FileError;
			}
		}
	}
	return Result;
}
