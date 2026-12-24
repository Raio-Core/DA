// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Persistence/DAChatPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DAChatPersistenceInternal
{
	/** A count, then an empty string at least: the smallest bytes one owner or entry can take. */
	constexpr int32 MinOwnerBytes = 4 + 4;
	constexpr int32 MinEntryBytes = 4 + 4;

	bool FailWith(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}
}

void DAChatPersistence::Write(const TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>>& Ignores, TArray<uint8>& OutData)
{
	TArray<FDAPlayerKey> Owners;
	for (const TPair<FDAPlayerKey, TArray<FDAChatIgnoreEntry>>& Pair : Ignores)
	{
		if (Pair.Key.IsValid() && !Pair.Value.IsEmpty())
		{
			Owners.Add(Pair.Key);
		}
	}
	Owners.Sort([](const FDAPlayerKey& A, const FDAPlayerKey& B) { return A.Id.Compare(B.Id, ESearchCase::CaseSensitive) < 0; });

	FDASaveWriter W;
	W.WriteU32(Owners.Num());
	for (const FDAPlayerKey& Owner : Owners)
	{
		// Entries keep their order: the list reads oldest first in game.
		const TArray<FDAChatIgnoreEntry>& List = Ignores[Owner];
		W.WriteString(Owner.Id);
		W.WriteU32(List.Num());
		for (const FDAChatIgnoreEntry& Entry : List)
		{
			W.WriteString(Entry.Key.Id);
			W.WriteString(Entry.Name);
		}
	}
	OutData = MoveTemp(W.GetBuffer());
}

bool DAChatPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>>& OutIgnores, FString& OutError)
{
	using namespace DAChatPersistenceInternal;
	if (SavedVersion != SectionVersion)
	{
		return FailWith(OutError, TEXT("chat section is a different version and no migration exists"));
	}

	FDASaveReader R(Data);
	int32 OwnerCount = 0;
	if (!R.ReadCount(OwnerCount, MinOwnerBytes) || OwnerCount > MaxOwners)
	{
		return FailWith(OutError, TEXT("chat header is damaged"));
	}

	TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>> Loaded;
	Loaded.Reserve(OwnerCount);
	for (int32 OwnerIndex = 0; OwnerIndex < OwnerCount; ++OwnerIndex)
	{
		FDAPlayerKey Owner;
		int32 EntryCount = 0;
		if (!R.ReadString(Owner.Id) || !R.ReadCount(EntryCount, MinEntryBytes) || EntryCount > MaxEntriesPerOwner)
		{
			return FailWith(OutError, TEXT("chat ignore list is damaged"));
		}
		if (!Owner.IsValid() || Loaded.Contains(Owner))
		{
			return FailWith(OutError, TEXT("chat ignore list has an empty or repeated owner"));
		}
		TArray<FDAChatIgnoreEntry>& List = Loaded.Add(Owner);
		List.Reserve(EntryCount);
		for (int32 EntryIndex = 0; EntryIndex < EntryCount; ++EntryIndex)
		{
			FDAChatIgnoreEntry Entry;
			if (!R.ReadString(Entry.Key.Id) || !R.ReadString(Entry.Name))
			{
				return FailWith(OutError, TEXT("chat ignore entry is damaged"));
			}
			if (!Entry.Key.IsValid())
			{
				return FailWith(OutError, TEXT("chat ignore entry has an empty key"));
			}
			List.Add(MoveTemp(Entry));
		}
	}
	if (!R.IsAtEnd())
	{
		return FailWith(OutError, TEXT("chat section has bytes after its last list"));
	}
	OutIgnores = MoveTemp(Loaded);
	return true;
}
