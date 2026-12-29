// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Persistence/DAEconomyWatchPersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DAEconomyWatchPersistencePrivate
{
	bool FailWith(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}

	void WriteDouble(FDASaveWriter& W, double Value)
	{
		uint64 Bits = 0;
		FMemory::Memcpy(&Bits, &Value, sizeof(Bits));
		W.WriteU64(Bits);
	}

	bool ReadDouble(FDASaveReader& R, double& Out)
	{
		uint64 Bits = 0;
		if (!R.ReadU64(Bits))
		{
			return false;
		}
		FMemory::Memcpy(&Out, &Bits, sizeof(Out));
		return FMath::IsFinite(Out);
	}

	bool ReadFiniteFloat(FDASaveReader& R, float& Out)
	{
		return R.ReadFloat(Out) && FMath::IsFinite(Out);
	}

	FString KeyText(FName Name) { return Name.ToString(); }
	const FString& KeyText(const FString& Text) { return Text; }

	template <typename TKey, typename TValue>
	TArray<TKey> SortedKeys(const TMap<TKey, TValue>& Map)
	{
		TArray<TKey> Keys;
		Map.GetKeys(Keys);
		Keys.Sort([](const TKey& A, const TKey& B) { return KeyText(A).Compare(KeyText(B), ESearchCase::CaseSensitive) < 0; });
		return Keys;
	}

	void WriteNameDoubles(FDASaveWriter& W, const TMap<FName, double>& Map)
	{
		const TArray<FName> Keys = SortedKeys(Map);
		W.WriteU32(Keys.Num());
		for (const FName Key : Keys)
		{
			W.WriteName(Key);
			WriteDouble(W, Map[Key]);
		}
	}

	bool ReadNameDoubles(FDASaveReader& R, TMap<FName, double>& Out)
	{
		int32 Count = 0;
		if (!R.ReadCount(Count, 4 + 8) || Count > DAEconomyWatchPersistence::MaxEntries)
		{
			return false;
		}
		for (int32 i = 0; i < Count; ++i)
		{
			FName Key;
			double Value = 0.0;
			if (!R.ReadName(Key) || !ReadDouble(R, Value))
			{
				return false;
			}
			Out.Add(Key, Value);
		}
		return true;
	}

	void WriteNameInts(FDASaveWriter& W, const TMap<FName, int64>& Map)
	{
		const TArray<FName> Keys = SortedKeys(Map);
		W.WriteU32(Keys.Num());
		for (const FName Key : Keys)
		{
			W.WriteName(Key);
			W.WriteI64(Map[Key]);
		}
	}

	bool ReadNameInts(FDASaveReader& R, TMap<FName, int64>& Out)
	{
		int32 Count = 0;
		if (!R.ReadCount(Count, 4 + 8) || Count > DAEconomyWatchPersistence::MaxEntries)
		{
			return false;
		}
		for (int32 i = 0; i < Count; ++i)
		{
			FName Key;
			int64 Value = 0;
			if (!R.ReadName(Key) || !R.ReadI64(Value))
			{
				return false;
			}
			Out.Add(Key, Value);
		}
		return true;
	}
}

void DAEconomyWatchPersistence::Write(const FDAEconomyWatchSave& Save, TArray<uint8>& OutData)
{
	using namespace DAEconomyWatchPersistencePrivate;
	FDASaveWriter W;
	WriteDouble(W, Save.Clock);
	W.WriteI64(Save.LifetimePostings);

	const TArray<FName> Assets = SortedKeys(Save.Balances);
	W.WriteU32(Assets.Num());
	for (const FName Asset : Assets)
	{
		W.WriteName(Asset);
		WriteNameInts(W, Save.Balances[Asset]);
	}
	WriteNameInts(W, Save.Baseline);

	W.WriteU32(Save.Flags.Num());
	for (const FDAEconomyFlag& Flag : Save.Flags)
	{
		W.WriteU8(static_cast<uint8>(Flag.Kind));
		W.WriteName(Flag.Subject);
		W.WriteName(Flag.Other);
		W.WriteName(Flag.Asset);
		W.WriteFloat(Flag.Score);
		W.WriteI32(Flag.Hits);
		WriteDouble(W, Flag.FirstSeen);
		WriteDouble(W, Flag.LastSeen);
		W.WriteBool(Flag.bOpen);
		W.WriteBool(Flag.bAcknowledged);
		W.WriteI64(Flag.LastAmount);
		W.WriteString(Flag.LastDetail);
	}

	const TArray<FString> PairKeys = SortedKeys(Save.Pairs);
	W.WriteU32(PairKeys.Num());
	for (const FString& Key : PairKeys)
	{
		const FDATradePairStats& P = Save.Pairs[Key];
		W.WriteName(P.A);
		W.WriteName(P.B);
		WriteDouble(W, P.GiftToA);
		WriteDouble(W, P.GiftToB);
		WriteDouble(W, P.Gross);
		WriteDouble(W, P.DepthWeighted);
		WriteDouble(W, P.Trades);
		WriteNameDoubles(W, P.UnitsToA);
		WriteNameDoubles(W, P.UnitsToB);
		W.WriteFloat(P.MinPlayHoursA);
		W.WriteFloat(P.MinPlayHoursB);
		WriteDouble(W, P.LastTime);
	}

	const TArray<FString> MarketKeys = SortedKeys(Save.Markets);
	W.WriteU32(MarketKeys.Num());
	for (const FString& Key : MarketKeys)
	{
		const FDATradeMarketStats& M = Save.Markets[Key];
		W.WriteName(M.Venue);
		W.WriteName(M.ItemId);
		WriteDouble(W, M.FairPrice);
		WriteDouble(W, M.Volume);
		WriteDouble(W, M.TypicalTrade);
		WriteNameDoubles(W, M.UnitsBy);
		WriteNameDoubles(W, M.PushBy);
		WriteNameDoubles(W, M.ImpactBy);
		WriteDouble(W, M.LastTime);
	}

	W.WriteFloat(Save.FeeScale);
	W.WriteBool(Save.Caravans.bSeeded);
	W.WriteI64(Save.Caravans.Purse);
	W.WriteU32(Save.Caravans.OnRoad.Num());
	for (const FDACaravanCargo& Cargo : Save.Caravans.OnRoad)
	{
		W.WriteName(Cargo.ItemId);
		W.WriteI32(Cargo.Count);
		W.WriteName(Cargo.To);
		WriteDouble(W, Cargo.ArriveAt);
		W.WriteI64(Cargo.SellLimit);
	}
	WriteNameInts(W, Save.Caravans.Stock);
	OutData = MoveTemp(W.GetBuffer());
}

bool DAEconomyWatchPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAEconomyWatchSave& OutSave, FString& OutError)
{
	using namespace DAEconomyWatchPersistencePrivate;
	if (SavedVersion != SectionVersion)
	{
		return FailWith(OutError, TEXT("economy watch section is a different version and no migration exists"));
	}
	FDASaveReader R(Data);
	FDAEconomyWatchSave Loaded;
	if (!ReadDouble(R, Loaded.Clock) || Loaded.Clock < 0.0 || !R.ReadI64(Loaded.LifetimePostings) || Loaded.LifetimePostings < 0)
	{
		return FailWith(OutError, TEXT("economy watch header is damaged"));
	}

	int32 AssetCount = 0;
	if (!R.ReadCount(AssetCount, 4 + 4) || AssetCount > MaxEntries)
	{
		return FailWith(OutError, TEXT("economy watch balances are damaged"));
	}
	for (int32 i = 0; i < AssetCount; ++i)
	{
		FName Asset;
		TMap<FName, int64> Holders;
		if (!R.ReadName(Asset) || !ReadNameInts(R, Holders) || Loaded.Balances.Contains(Asset))
		{
			return FailWith(OutError, TEXT("economy watch balance is damaged or repeated"));
		}
		Loaded.Balances.Add(Asset, MoveTemp(Holders));
	}
	if (!ReadNameInts(R, Loaded.Baseline))
	{
		return FailWith(OutError, TEXT("economy watch baseline is damaged"));
	}

	int32 FlagCount = 0;
	if (!R.ReadCount(FlagCount, 1 + 12 + 4 + 4 + 16 + 2 + 8 + 4) || FlagCount > MaxEntries)
	{
		return FailWith(OutError, TEXT("economy watch flags are damaged"));
	}
	for (int32 i = 0; i < FlagCount; ++i)
	{
		FDAEconomyFlag Flag;
		uint8 Kind = 0;
		if (!R.ReadU8(Kind) || Kind > static_cast<uint8>(EDAEconomyFindingKind::PriceManipulation) || !R.ReadName(Flag.Subject) || !R.ReadName(Flag.Other)
			|| !R.ReadName(Flag.Asset) || !ReadFiniteFloat(R, Flag.Score) || !R.ReadI32(Flag.Hits) || !ReadDouble(R, Flag.FirstSeen)
			|| !ReadDouble(R, Flag.LastSeen) || !R.ReadBool(Flag.bOpen) || !R.ReadBool(Flag.bAcknowledged) || !R.ReadI64(Flag.LastAmount)
			|| !R.ReadString(Flag.LastDetail))
		{
			return FailWith(OutError, TEXT("economy watch flag is damaged"));
		}
		Flag.Kind = static_cast<EDAEconomyFindingKind>(Kind);
		Flag.Score = FMath::Clamp(Flag.Score, 0.f, 1.f);
		Loaded.Flags.Add(MoveTemp(Flag));
	}

	int32 PairCount = 0;
	if (!R.ReadCount(PairCount, 8 + 40 + 8 + 8 + 8) || PairCount > MaxEntries)
	{
		return FailWith(OutError, TEXT("economy watch pairs are damaged"));
	}
	for (int32 i = 0; i < PairCount; ++i)
	{
		FDATradePairStats P;
		if (!R.ReadName(P.A) || !R.ReadName(P.B) || !ReadDouble(R, P.GiftToA) || !ReadDouble(R, P.GiftToB) || !ReadDouble(R, P.Gross)
			|| !ReadDouble(R, P.DepthWeighted) || !ReadDouble(R, P.Trades) || !ReadNameDoubles(R, P.UnitsToA) || !ReadNameDoubles(R, P.UnitsToB)
			|| !ReadFiniteFloat(R, P.MinPlayHoursA) || !ReadFiniteFloat(R, P.MinPlayHoursB) || !ReadDouble(R, P.LastTime))
		{
			return FailWith(OutError, TEXT("economy watch pair is damaged"));
		}
		if (P.A.IsNone() || P.B.IsNone() || P.A == P.B || P.Gross < 0.0 || P.GiftToA < 0.0 || P.GiftToB < 0.0 || P.Trades < 0.0)
		{
			return FailWith(OutError, TEXT("economy watch pair has a bad value"));
		}
		const FString Key = FDATradeWatch::PairKey(P.A, P.B);
		if (Loaded.Pairs.Contains(Key))
		{
			return FailWith(OutError, TEXT("economy watch pair is repeated"));
		}
		Loaded.Pairs.Add(Key, MoveTemp(P));
	}

	int32 MarketCount = 0;
	if (!R.ReadCount(MarketCount, 8 + 24 + 12 + 8) || MarketCount > MaxEntries)
	{
		return FailWith(OutError, TEXT("economy watch markets are damaged"));
	}
	for (int32 i = 0; i < MarketCount; ++i)
	{
		FDATradeMarketStats M;
		if (!R.ReadName(M.Venue) || !R.ReadName(M.ItemId) || !ReadDouble(R, M.FairPrice) || !ReadDouble(R, M.Volume) || !ReadDouble(R, M.TypicalTrade)
			|| !ReadNameDoubles(R, M.UnitsBy) || !ReadNameDoubles(R, M.PushBy) || !ReadNameDoubles(R, M.ImpactBy) || !ReadDouble(R, M.LastTime))
		{
			return FailWith(OutError, TEXT("economy watch market is damaged"));
		}
		if (M.ItemId.IsNone() || M.FairPrice < 0.0 || M.Volume < 0.0)
		{
			return FailWith(OutError, TEXT("economy watch market has a bad value"));
		}
		const FString Key = FDATradeWatch::MarketKey(M.Venue, M.ItemId);
		if (Loaded.Markets.Contains(Key))
		{
			return FailWith(OutError, TEXT("economy watch market is repeated"));
		}
		Loaded.Markets.Add(Key, MoveTemp(M));
	}

	int32 CargoCount = 0;
	if (!ReadFiniteFloat(R, Loaded.FeeScale) || Loaded.FeeScale <= 0.f || Loaded.FeeScale > 10.f || !R.ReadBool(Loaded.Caravans.bSeeded)
		|| !R.ReadI64(Loaded.Caravans.Purse) || Loaded.Caravans.Purse < 0 || !R.ReadCount(CargoCount, 4 + 4 + 4 + 8 + 8) || CargoCount > MaxEntries)
	{
		return FailWith(OutError, TEXT("economy watch fees or caravans are damaged"));
	}
	for (int32 i = 0; i < CargoCount; ++i)
	{
		FDACaravanCargo Cargo;
		if (!R.ReadName(Cargo.ItemId) || !R.ReadI32(Cargo.Count) || !R.ReadName(Cargo.To) || !ReadDouble(R, Cargo.ArriveAt) || !R.ReadI64(Cargo.SellLimit))
		{
			return FailWith(OutError, TEXT("economy watch cargo is damaged"));
		}
		if (Cargo.ItemId.IsNone() || Cargo.To.IsNone() || Cargo.Count <= 0 || Cargo.SellLimit <= 0)
		{
			return FailWith(OutError, TEXT("economy watch cargo has a bad value"));
		}
		Loaded.Caravans.OnRoad.Add(MoveTemp(Cargo));
	}
	if (!ReadNameInts(R, Loaded.Caravans.Stock))
	{
		return FailWith(OutError, TEXT("economy watch caravan stock is damaged"));
	}
	for (const TPair<FName, int64>& Stock : Loaded.Caravans.Stock)
	{
		if (Stock.Key.IsNone() || Stock.Value < 0)
		{
			return FailWith(OutError, TEXT("economy watch caravan stock has a bad value"));
		}
	}
	if (!R.IsAtEnd())
	{
		return FailWith(OutError, TEXT("economy watch section has bytes after its end"));
	}
	OutSave = MoveTemp(Loaded);
	return true;
}
