// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAPlayerPersons.h"
#include "Market/DAMarketTypes.h"
#include "Persistence/DASaveCodec.h"

int64 FDAPlayerPersonRegistry::FindOrAssign(FName Key)
{
	if (Key.IsNone())
	{
		return 0;
	}
	if (const int64* Found = Ids.Find(Key))
	{
		return *Found;
	}
	const int64 Id = NextId++;
	Ids.Add(Key, Id);
	return Id;
}

int64 FDAPlayerPersonRegistry::Find(FName Key) const
{
	const int64* Found = Ids.Find(Key);
	return Found ? *Found : 0;
}

void DAPlayerPersonPersistence::Write(const FDAPlayerPersonRegistry& Registry, TArray<uint8>& OutData)
{
	TArray<FName> Keys;
	for (const TPair<FName, int64>& Pair : Registry.GetAll())
	{
		if (FDATraderId::Player(Pair.Key).IsPersistable())
		{
			Keys.Add(Pair.Key);
		}
	}
	Keys.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });

	FDASaveWriter W;
	W.WriteI64(Registry.GetNextId());
	W.WriteI32(Keys.Num());
	for (const FName Key : Keys)
	{
		W.WriteName(Key);
		W.WriteI64(Registry.GetAll()[Key]);
	}
	OutData = W.GetBuffer();
}

bool DAPlayerPersonPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAPlayerPersonRegistry& OutRegistry, FString& OutError)
{
	if (SavedVersion != SectionVersion)
	{
		OutError = TEXT("player person section is from an unknown version");
		return false;
	}
	constexpr int32 MaxPlayers = 10000000;
	FDASaveReader R(Data);
	int64 NextId = 0;
	int32 Count = 0;
	if (!R.ReadI64(NextId) || NextId < 1 || !R.ReadCount(Count, 4 + 8) || Count > MaxPlayers)
	{
		OutError = TEXT("player person section header is bad");
		return false;
	}
	TMap<FName, int64> Ids;
	TSet<int64> Used;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FName Key;
		int64 Id = 0;
		if (!R.ReadName(Key) || !R.ReadI64(Id) || Key.IsNone() || Id < 1 || Id >= NextId || Ids.Contains(Key) || Used.Contains(Id))
		{
			OutError = TEXT("player person entry is bad");
			return false;
		}
		Ids.Add(Key, Id);
		Used.Add(Id);
	}
	if (!R.IsAtEnd())
	{
		OutError = TEXT("player person section has extra bytes");
		return false;
	}
	OutRegistry.Reset(MoveTemp(Ids), NextId);
	return true;
}
