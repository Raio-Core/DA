// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DATownPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DATownPersistencePrivate
{
	/** The codec has no double, so values travel as their exact 64 bits. */
	void WriteExact(FDASaveWriter& W, double Value)
	{
		uint64 Bits = 0;
		FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
		W.WriteU64(Bits);
	}

	/** Every saved double is an amount: finite and never negative. */
	bool ReadAmount(FDASaveReader& R, double& Out)
	{
		uint64 Bits = 0;
		if (!R.ReadU64(Bits))
		{
			return false;
		}
		FMemory::Memcpy(&Out, &Bits, sizeof(Out));
		return FMath::IsFinite(Out) && Out >= 0.0;
	}
}

void DATownPersistence::Write(const TArray<FDATownState>& Towns, TArray<uint8>& OutData)
{
	using namespace DATownPersistencePrivate;
	FDASaveWriter W;
	W.WriteI32(Towns.Num());
	for (const FDATownState& Town : Towns)
	{
		W.WriteName(Town.Region);
		W.WriteName(Town.FactionId);
		W.WriteBool(Town.bFounded);
		W.WriteI32(Town.FoundedPeople);
		W.WriteI32(Town.DaysCounted);
		W.WriteI64(Town.LastCountDay);
		WriteExact(W, Town.LastCountSimSeconds);
		W.WriteI64(Town.EmptySinceDay);
		WriteExact(W, Town.Averages.People);
		WriteExact(W, Town.Averages.FoodDays);
		WriteExact(W, Town.Averages.StarvingShare);
		WriteExact(W, Town.Averages.IdleShare);
		WriteExact(W, Town.Averages.KilledShare);
		W.WriteU8(static_cast<uint8>(Town.Mood));

		TArray<FName> Items;
		Town.Store.GetKeys(Items);
		Items.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
		W.WriteI32(Items.Num());
		for (const FName Item : Items)
		{
			W.WriteName(Item);
			W.WriteI32(Town.Store.FindRef(Item));
		}
	}
	OutData = W.GetBuffer();
}

bool DATownPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDATownState>& OutTowns, FString& OutError)
{
	using namespace DATownPersistencePrivate;
	if (SavedVersion < 1 || SavedVersion > SectionVersion)
	{
		OutError = TEXT("town section is from an unknown version");
		return false;
	}
	FDASaveReader R(Data);
	int32 Count = 0;
	const bool bHasStore = SavedVersion >= 2;
	// Two names (4-byte lengths), a bool, two I32, two I64, six doubles and the mood; then the number of items in store.
	if (!R.ReadCount(Count, 4 + 4 + 1 + 4 + 4 + 8 + 8 + 8 * 6 + 1 + (bHasStore ? 4 : 0)) || Count > MaxTowns)
	{
		OutError = TEXT("town section has a bad count");
		return false;
	}
	TArray<FDATownState> Towns;
	TSet<FName> Regions;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDATownState Town;
		uint8 SavedMood = 0;
		if (!R.ReadName(Town.Region) || !R.ReadName(Town.FactionId) || !R.ReadBool(Town.bFounded) || !R.ReadI32(Town.FoundedPeople)
			|| !R.ReadI32(Town.DaysCounted) || !R.ReadI64(Town.LastCountDay) || !ReadAmount(R, Town.LastCountSimSeconds)
			|| !R.ReadI64(Town.EmptySinceDay) || !ReadAmount(R, Town.Averages.People) || !ReadAmount(R, Town.Averages.FoodDays)
			|| !ReadAmount(R, Town.Averages.StarvingShare) || !ReadAmount(R, Town.Averages.IdleShare)
			|| !ReadAmount(R, Town.Averages.KilledShare) || !R.ReadU8(SavedMood))
		{
			OutError = TEXT("town section is cut short or holds a bad number");
			return false;
		}
		if (Town.Region.IsNone() || Regions.Contains(Town.Region) || Town.FoundedPeople < 0 || Town.DaysCounted < 0 || Town.LastCountDay < -1
			|| Town.EmptySinceDay < -1 || SavedMood > static_cast<uint8>(EDATownMood::Empty))
		{
			OutError = TEXT("town section has a bad town");
			return false;
		}
		int32 NumItems = 0;
		if (bHasStore && (!R.ReadCount(NumItems, 4 + 4) || NumItems > MaxStoreItems))
		{
			OutError = TEXT("town section has a bad store");
			return false;
		}
		for (int32 ItemIndex = 0; ItemIndex < NumItems; ++ItemIndex)
		{
			FName Item;
			int32 Held = 0;
			if (!R.ReadName(Item) || !R.ReadI32(Held) || Item.IsNone() || Held <= 0 || Town.Store.Contains(Item))
			{
				OutError = TEXT("town section has a bad store");
				return false;
			}
			Town.Store.Add(Item, Held);
		}
		Regions.Add(Town.Region);
		Town.Mood = static_cast<EDATownMood>(SavedMood);
		Towns.Add(MoveTemp(Town));
	}
	if (!R.IsAtEnd())
	{
		OutError = TEXT("town section has extra bytes");
		return false;
	}
	OutTowns = MoveTemp(Towns);
	return true;
}
