// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DATreasureTypes.h"

#include "Math/RandomStream.h"
#include "Persistence/DASaveCodec.h"

TArray<FDAItemAmount> FDATreasureLogic::RollContents(TConstArrayView<FDATreasureItem> Lines, FRandomStream& Stream)
{
	TArray<FDAItemAmount> Out;
	for (const FDATreasureItem& Line : Lines)
	{
		// Both rolls always happen, so adding a line at the end never changes the ones before it.
		const float Luck = Stream.FRand();
		const int32 Min = FMath::Max(1, Line.MinCount);
		const int32 Count = Stream.RandRange(Min, FMath::Max(Min, Line.MaxCount));
		if (!Line.ItemId.IsNone() && Luck < Line.Chance)
		{
			Out.Emplace(Line.ItemId, Count);
		}
	}
	return Out;
}

void FDATreasureLedger::MarkEmptied(FName SiteId, int64 RefillsAt)
{
	if (!SiteId.IsNone())
	{
		EmptyUntil.Add(SiteId, RefillsAt);
	}
}

bool FDATreasureLedger::IsEmpty(FName SiteId, int64 Now, int64& OutRefillsAt) const
{
	OutRefillsAt = Forever;
	const int64* Until = EmptyUntil.Find(SiteId);
	if (!Until || (*Until != Forever && *Until <= Now))
	{
		return false;
	}
	OutRefillsAt = *Until;
	return true;
}

void FDATreasureLedger::Prune(int64 Now)
{
	for (auto It = EmptyUntil.CreateIterator(); It; ++It)
	{
		if (It.Value() != Forever && It.Value() <= Now)
		{
			It.RemoveCurrent();
		}
	}
}

void FDATreasureLedger::Write(TArray<uint8>& OutData) const
{
	FDASaveWriter Writer;
	Writer.WriteI32(EmptyUntil.Num());
	for (const TPair<FName, int64>& Pair : EmptyUntil)
	{
		Writer.WriteName(Pair.Key);
		Writer.WriteI64(Pair.Value);
	}
	OutData = Writer.GetBuffer();
}

bool FDATreasureLedger::Read(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	if (SavedVersion != SectionVersion)
	{
		OutError = TEXT("treasure section is from an unknown version");
		return false;
	}
	FDASaveReader Reader(Data);
	int32 Count = 0;
	// A name is at least its length prefix; the time is 8 bytes.
	if (!Reader.ReadCount(Count, 9))
	{
		OutError = TEXT("treasure section has a bad count");
		return false;
	}
	TMap<FName, int64> Loaded;
	for (int32 I = 0; I < Count; ++I)
	{
		FName SiteId;
		int64 RefillsAt = 0;
		if (!Reader.ReadName(SiteId) || !Reader.ReadI64(RefillsAt) || SiteId.IsNone() || RefillsAt < 0)
		{
			OutError = TEXT("treasure section is damaged");
			return false;
		}
		Loaded.Add(SiteId, RefillsAt);
	}
	if (!Reader.IsAtEnd())
	{
		OutError = TEXT("treasure section has trailing bytes");
		return false;
	}
	EmptyUntil = MoveTemp(Loaded);
	return true;
}
