// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Persistence/DASaveRecords.h"

/** Why reading a saved record did or did not work. */
enum class EDASaveLoadResult : uint8
{
	Success,
	/** No saved record exists. A first start, or a new player. */
	NotFound,
	/** The bytes are damaged: wrong magic, wrong length or a checksum mismatch. */
	Corrupt,
	/** The record is a different kind than asked for. */
	WrongType,
	/** Written by a newer build. Refused, and never overwritten, so the newer data survives a rollback. */
	VersionTooNew,
	/** Written by an older build and no migration step exists to bring it up to date. */
	NoMigration,
	/** The envelope is fine but a field is out of range or the body does not parse. */
	BadData,
	/** The file system or store failed. */
	IoError,
};

DAGAMEPLAY_API const TCHAR* LexToString(EDASaveLoadResult Result);

/**
 * Appends values to a byte buffer in a fixed little-endian layout, so files read the same on any platform.
 * Strings and names are UTF-8 with a byte-length prefix.
 */
class DAGAMEPLAY_API FDASaveWriter
{
public:
	void WriteU8(uint8 Value);
	void WriteU16(uint16 Value);
	void WriteU32(uint32 Value);
	void WriteU64(uint64 Value);
	void WriteI32(int32 Value) { WriteU32(static_cast<uint32>(Value)); }
	void WriteI64(int64 Value) { WriteU64(static_cast<uint64>(Value)); }
	void WriteBool(bool bValue) { WriteU8(bValue ? 1 : 0); }
	void WriteFloat(float Value);
	void WriteString(const FString& Value);
	void WriteName(FName Value);
	/** Length-prefixed bytes. */
	void WriteBytes(TConstArrayView<uint8> Bytes);
	void WriteRaw(const uint8* Data, int32 Num);

	const TArray<uint8>& GetBuffer() const { return Buffer; }
	TArray<uint8>& GetBuffer() { return Buffer; }

private:
	TArray<uint8> Buffer;
};

/**
 * Reads what FDASaveWriter wrote. Every read is bounds-checked: once any read fails, the reader stays failed and
 * every later read fails too, so parsing code can check once at the end. Counts are checked against the bytes
 * left before anything is allocated, so a damaged length can never ask for gigabytes.
 */
class DAGAMEPLAY_API FDASaveReader
{
public:
	/** Longest string or name accepted, in bytes. */
	static constexpr int32 MaxStringBytes = 64 * 1024;

	explicit FDASaveReader(TConstArrayView<uint8> InData) : Data(InData) {}

	bool ReadU8(uint8& Out);
	bool ReadU16(uint16& Out);
	bool ReadU32(uint32& Out);
	bool ReadU64(uint64& Out);
	bool ReadI32(int32& Out);
	bool ReadI64(int64& Out);
	bool ReadBool(bool& bOut);
	bool ReadFloat(float& Out);
	bool ReadString(FString& Out);
	bool ReadName(FName& Out);
	bool ReadBytes(TArray<uint8>& Out);
	bool ReadRaw(uint8* Out, int32 Num);

	/** Reads an element count and checks Count x MinBytesPerElement bytes are left. */
	bool ReadCount(int32& OutCount, int32 MinBytesPerElement);

	bool HasFailed() const { return bFailed; }
	bool IsAtEnd() const { return Offset == Data.Num(); }
	int32 Remaining() const { return Data.Num() - Offset; }

private:
	bool Fail() { bFailed = true; return false; }
	bool Take(int32 Num, const uint8*& OutPtr);

	TConstArrayView<uint8> Data;
	int32 Offset = 0;
	bool bFailed = false;
};

/** One schema upgrade: rewrites a payload of version N into version N+1. Returns false (with a reason) to refuse. */
using FDASaveMigrationStep = TFunction<bool(TArray<uint8>& /*InOutPayload*/, FString& /*OutError*/)>;

/**
 * Upgrade steps per record type. When a record's layout changes, bump that type's schema version in FDASaveCodec,
 * write the new layout, and register a step from the old version that rewrites old payloads into the new layout.
 * Steps chain: a version 1 record loads in a version 3 build through steps 1->2 and 2->3.
 */
class DAGAMEPLAY_API FDASaveMigrations
{
public:
	void Register(const FString& RecordType, uint32 FromVersion, FDASaveMigrationStep Step);
	bool HasStep(const FString& RecordType, uint32 FromVersion) const;

	/** Brings Payload from InOutVersion up to TargetVersion. On failure Payload may be part-changed; discard it. */
	EDASaveLoadResult Upgrade(const FString& RecordType, uint32& InOutVersion, uint32 TargetVersion, TArray<uint8>& Payload, FString& OutError) const;

private:
	TMap<FString, TMap<uint32, FDASaveMigrationStep>> Steps;
};

/**
 * Turns save records into bytes and back.
 *
 * File layout (all little-endian):
 *   "DASV" magic, u16 envelope version, string record type, u32 schema version,
 *   u64 payload size, u32 CRC32 of the payload, payload bytes.
 *
 * The envelope is the same for every record type, so new kinds of record (NPC data, a database export) reuse it.
 * Records from newer builds are refused rather than guessed at; older ones go through FDASaveMigrations.
 */
class DAGAMEPLAY_API FDASaveCodec
{
public:
	static constexpr uint16 EnvelopeVersion = 1;

	static const TCHAR* const PlayerRecordType; // "Player"
	static const TCHAR* const WorldRecordType;  // "World"

	/** Bump when the player body layout changes, and register a migration from the old version. */
	static constexpr uint32 PlayerSchemaVersion = 1;
	/** Bump when the world body layout (markets included) changes, and register a migration from the old version. */
	static constexpr uint32 WorldSchemaVersion = 1;

	FDASaveMigrations& GetMigrations() { return Migrations; }
	const FDASaveMigrations& GetMigrations() const { return Migrations; }

	// ---- Envelope ----

	static TArray<uint8> Wrap(const FString& RecordType, uint32 SchemaVersion, TConstArrayView<uint8> Payload);

	/** Checks magic, envelope version, size and checksum. Does not upgrade. */
	static EDASaveLoadResult Unwrap(TConstArrayView<uint8> Bytes, FString& OutRecordType, uint32& OutSchemaVersion, TArray<uint8>& OutPayload, FString& OutError);

	/** Unwraps, checks the record type, refuses newer versions and runs migrations for older ones. */
	EDASaveLoadResult UnwrapCurrent(TConstArrayView<uint8> Bytes, const FString& ExpectedType, uint32 CurrentVersion, TArray<uint8>& OutPayload, FString& OutError) const;

	// ---- Records ----

	TArray<uint8> EncodePlayer(const FDAPlayerSaveRecord& Record) const;
	EDASaveLoadResult DecodePlayer(TConstArrayView<uint8> Bytes, FDAPlayerSaveRecord& OutRecord, FString& OutError) const;

	TArray<uint8> EncodeWorld(const FDAWorldSaveRecord& Record) const;
	EDASaveLoadResult DecodeWorld(TConstArrayView<uint8> Bytes, FDAWorldSaveRecord& OutRecord, FString& OutError) const;

	// ---- Bodies (current layout), public for migration steps and tests ----

	static void WritePlayerBody(FDASaveWriter& Writer, const FDAPlayerSaveRecord& Record);
	static bool ReadPlayerBody(FDASaveReader& Reader, FDAPlayerSaveRecord& OutRecord);

	static void WriteMarketBody(FDASaveWriter& Writer, const FDAMarketSaveRecord& Record);
	static bool ReadMarketBody(FDASaveReader& Reader, FDAMarketSaveRecord& OutRecord);

	static void WriteSections(FDASaveWriter& Writer, const TArray<FDASaveSection>& Sections);
	static bool ReadSections(FDASaveReader& Reader, TArray<FDASaveSection>& OutSections);

private:
	FDASaveMigrations Migrations;
};
