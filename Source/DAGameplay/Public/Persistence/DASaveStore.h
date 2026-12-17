// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Persistence/DASaveCodec.h"

/**
 * The few file operations the save store needs. The real one (FDASaveFileSystems::CreatePlatform) wraps the
 * engine's platform file layer; tests use an in-memory one that can fail on purpose.
 */
class DAGAMEPLAY_API IDASaveFileSystem
{
public:
	virtual ~IDASaveFileSystem() = default;

	virtual bool FileExists(const FString& Path) const = 0;
	virtual bool ReadFile(const FString& Path, TArray<uint8>& OutBytes) const = 0;

	/** Creates or truncates Path, writes Bytes and flushes them to the disk before returning. */
	virtual bool WriteFileDurable(const FString& Path, TConstArrayView<uint8> Bytes) = 0;

	/**
	 * Moves From over To in one step: afterwards To is either the old file or the new one, never missing or
	 * half-written, even if the process dies during the call.
	 */
	virtual bool ReplaceFileAtomic(const FString& From, const FString& To) = 0;

	virtual bool CopyFile(const FString& From, const FString& To) = 0;
	virtual bool DeleteFile(const FString& Path) = 0;
	virtual bool MakeDirectory(const FString& Path) = 0;

	/** File names (not paths) directly inside Directory. */
	virtual bool ListFiles(const FString& Directory, TArray<FString>& OutFileNames) const = 0;
};

/** Which on-disk copy of a record to read. */
enum class EDASaveCopy : uint8
{
	/** The committed file. */
	Primary,
	/** A write that finished but may not have been moved into place (crash between write and replace). */
	Temp,
	/** The committed file as it was before the last write. */
	Backup,
};

/**
 * Where records live. Records are opaque bytes (an FDASaveCodec envelope) grouped by category and key.
 * The file store below is the first backend; a database backend implements the same interface (see TDD 09).
 */
class DAGAMEPLAY_API IDASaveStore
{
public:
	virtual ~IDASaveStore() = default;

	/** Writes atomically: after a crash at any point, either the old record or the new one is readable. */
	virtual EDASaveLoadResult Write(const FString& Category, const FString& Key, TConstArrayView<uint8> Bytes, FString& OutError) = 0;

	/** Reads one copy as raw bytes. NotFound if that copy does not exist. Does not validate. */
	virtual EDASaveLoadResult Read(const FString& Category, const FString& Key, EDASaveCopy Copy, TArray<uint8>& OutBytes, FString& OutError) const = 0;

	/** Every key with any copy in Category. */
	virtual bool ListKeys(const FString& Category, TArray<FString>& OutKeys) const = 0;

	/** For logs. */
	virtual FString Describe() const = 0;
};

/**
 * Records as files: Root/Category/k-<key>.dasave, with .tmp and .bak beside it.
 *
 * A write goes: write .tmp and flush it to disk, read it back and compare, copy the current file to .bak,
 * then atomically replace the file with .tmp. A crash before the replace leaves the old file; a crash after
 * leaves the new one. Readers can still fall back to .tmp or .bak if a file is damaged.
 *
 * Keys are escaped into file names that are safe on Windows and case-insensitive file systems: lowercase letters,
 * digits, '_' and '-' are kept, every other byte of the key's UTF-8 becomes ~XX. The original key is stored inside
 * the record too.
 */
class DAGAMEPLAY_API FDAFileSaveStore : public IDASaveStore
{
public:
	static constexpr const TCHAR* Extension = TEXT(".dasave");
	static constexpr const TCHAR* TempSuffix = TEXT(".tmp");
	static constexpr const TCHAR* BackupSuffix = TEXT(".bak");
	/** Longest escaped key accepted, so file names stay under every platform's limit. */
	static constexpr int32 MaxEncodedKeyLength = 180;

	FDAFileSaveStore(TSharedRef<IDASaveFileSystem> InFileSystem, const FString& InRootDirectory);

	virtual EDASaveLoadResult Write(const FString& Category, const FString& Key, TConstArrayView<uint8> Bytes, FString& OutError) override;
	virtual EDASaveLoadResult Read(const FString& Category, const FString& Key, EDASaveCopy Copy, TArray<uint8>& OutBytes, FString& OutError) const override;
	virtual bool ListKeys(const FString& Category, TArray<FString>& OutKeys) const override;
	virtual FString Describe() const override;

	/** Escapes Key into a file stem ("k-..."). Empty if the key is empty or too long. */
	static FString EncodeKey(const FString& Key);
	/** Reverses EncodeKey. False if FileStem is not something EncodeKey makes. */
	static bool DecodeKey(const FString& FileStem, FString& OutKey);

	FString GetPath(const FString& Category, const FString& Key, EDASaveCopy Copy) const;

	const FString& GetRootDirectory() const { return RootDirectory; }

private:
	static bool IsValidCategory(const FString& Category);

	TSharedRef<IDASaveFileSystem> FileSystem;
	FString RootDirectory;
};

/** Factories for the real file system. */
struct DAGAMEPLAY_API FDASaveFileSystems
{
	/** The engine's platform file layer, with an atomic replace on Windows (MoveFileEx) and POSIX (rename). */
	static TSharedRef<IDASaveFileSystem> CreatePlatform();
};
