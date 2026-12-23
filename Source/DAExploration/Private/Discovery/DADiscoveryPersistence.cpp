// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Discovery/DADiscoveryPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DADiscoveryPersistencePrivate
{
	/** A name or string is at least its 4-byte length. */
	constexpr int32 MinNameBytes = 4;

	bool CheckVersion(uint32 SavedVersion, const TCHAR* What, FString& OutError)
	{
		if (SavedVersion == DADiscoveryPersistence::SectionVersion)
		{
			return true;
		}
		OutError = FString::Printf(TEXT("%s section version %u is not %u"), What, SavedVersion, DADiscoveryPersistence::SectionVersion);
		return false;
	}
}

void DADiscoveryPersistence::WriteRecord(const FDADiscoveryRecord& Record, TArray<uint8>& OutData)
{
	FDASaveWriter Writer;
	Writer.WriteU32(static_cast<uint32>(Record.States.Num()));
	for (const TPair<FName, uint8>& Pair : Record.States)
	{
		Writer.WriteName(Pair.Key);
		Writer.WriteU8(Pair.Value);
	}
	Writer.WriteU32(static_cast<uint32>(Record.PaidSets.Num()));
	for (const FName Id : Record.PaidSets)
	{
		Writer.WriteName(Id);
	}
	OutData = MoveTemp(Writer.GetBuffer());
}

bool DADiscoveryPersistence::ReadRecord(uint32 SavedVersion, const TArray<uint8>& Data, FDADiscoveryRecord& OutRecord, FString& OutError)
{
	using namespace DADiscoveryPersistencePrivate;
	if (!CheckVersion(SavedVersion, TEXT("discoveries"), OutError))
	{
		return false;
	}
	FDASaveReader Reader(Data);
	FDADiscoveryRecord Loaded;
	int32 Count = 0;
	if (!Reader.ReadCount(Count, MinNameBytes + 1) || Count > MaxEntries)
	{
		OutError = TEXT("discoveries: bad count");
		return false;
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FName Id;
		uint8 State = 0;
		Reader.ReadName(Id);
		Reader.ReadU8(State);
		if (Reader.HasFailed() || Id.IsNone() || State == 0 || (State & ~DADiscoveryState::All) != 0 || Loaded.States.Contains(Id))
		{
			OutError = FString::Printf(TEXT("discoveries: bad place %d"), Index);
			return false;
		}
		Loaded.States.Add(Id, State);
	}
	if (!Reader.ReadCount(Count, MinNameBytes) || Count > MaxEntries)
	{
		OutError = TEXT("discoveries: bad collection count");
		return false;
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FName Id;
		Reader.ReadName(Id);
		if (Reader.HasFailed() || Id.IsNone() || Loaded.PaidSets.Contains(Id))
		{
			OutError = FString::Printf(TEXT("discoveries: bad collection %d"), Index);
			return false;
		}
		Loaded.PaidSets.Add(Id);
	}
	if (!Reader.IsAtEnd())
	{
		OutError = TEXT("discoveries: trailing bytes");
		return false;
	}
	OutRecord = MoveTemp(Loaded);
	return true;
}

void DADiscoveryPersistence::WriteFirsts(const TMap<FName, FString>& Firsts, TArray<uint8>& OutData)
{
	FDASaveWriter Writer;
	Writer.WriteU32(static_cast<uint32>(Firsts.Num()));
	for (const TPair<FName, FString>& Pair : Firsts)
	{
		Writer.WriteName(Pair.Key);
		Writer.WriteString(Pair.Value.Left(MaxNameLength));
	}
	OutData = MoveTemp(Writer.GetBuffer());
}

bool DADiscoveryPersistence::ReadFirsts(uint32 SavedVersion, const TArray<uint8>& Data, TMap<FName, FString>& OutFirsts, FString& OutError)
{
	using namespace DADiscoveryPersistencePrivate;
	if (!CheckVersion(SavedVersion, TEXT("first finders"), OutError))
	{
		return false;
	}
	FDASaveReader Reader(Data);
	TMap<FName, FString> Loaded;
	int32 Count = 0;
	if (!Reader.ReadCount(Count, MinNameBytes * 2) || Count > MaxEntries)
	{
		OutError = TEXT("first finders: bad count");
		return false;
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FName Id;
		FString Who;
		Reader.ReadName(Id);
		Reader.ReadString(Who);
		if (Reader.HasFailed() || Id.IsNone() || Who.Len() > MaxNameLength || Loaded.Contains(Id))
		{
			OutError = FString::Printf(TEXT("first finders: bad entry %d"), Index);
			return false;
		}
		Loaded.Add(Id, Who);
	}
	if (!Reader.IsAtEnd())
	{
		OutError = TEXT("first finders: trailing bytes");
		return false;
	}
	OutFirsts = MoveTemp(Loaded);
	return true;
}
