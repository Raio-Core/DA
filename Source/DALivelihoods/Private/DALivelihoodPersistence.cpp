// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DALivelihoodPersistence.h"
#include "GameFramework/PlayerState.h"
#include "Market/DAMarketComponent.h"
#include "Market/DAMarketTypes.h"
#include "Persistence/DASaveCodec.h"

FName DALivelihoodKeys::PlayerKey(const APlayerState* PlayerState)
{
	return PlayerState ? UDAMarketComponent::MakeTraderId(PlayerState).Key : NAME_None;
}

bool DALivelihoodKeys::IsSaved(FName Key)
{
	return FDATraderId::Player(Key).IsPersistable();
}

namespace DALivelihoodPersistencePrivate
{
	// Sanity limits: a section claiming more than this is corrupt, not big.
	constexpr int32 MaxContracts = 100000;
	constexpr int32 MaxOwedPerContract = 64;
	constexpr int32 MaxPlayers = 1000000;
	constexpr int32 MaxFactions = 256;
	constexpr int32 MaxRegions = 100000;
	constexpr int32 MaxFronts = 1024;
	constexpr int32 MaxBatches = 100000;
	constexpr int32 MaxNpcLedgers = 1000000;
	// Smallest encodings, for ReadCount: a name or string is at least its 4-byte length.
	constexpr int32 NameBytes = 4;

	/** The codec has no double, so values travel as their exact 64 bits (as the world clock does). */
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
		double Value = 0.0;
		FMemory::Memcpy(&Value, &Bits, sizeof(Value));
		if (!FMath::IsFinite(Value))
		{
			return false;
		}
		Out = Value;
		return true;
	}

	bool Fail(FString& OutError, const TCHAR* Reason)
	{
		OutError = Reason;
		return false;
	}

	template <typename ValueType>
	TArray<FName> SortedKeys(const TMap<FName, ValueType>& Map)
	{
		TArray<FName> Keys;
		Map.GetKeys(Keys);
		Keys.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
		return Keys;
	}

	void WriteLedgerBody(FDASaveWriter& W, const FDAPerishableLedger& Ledger)
	{
		W.WriteI32(Ledger.Batches.Num());
		for (const FDAPerishableBatch& Batch : Ledger.Batches)
		{
			W.WriteName(Batch.ItemId);
			W.WriteI32(Batch.Count);
			WriteDouble(W, Batch.AcquiredWorldHours);
		}
	}

	bool ReadLedgerBody(FDASaveReader& R, FDAPerishableLedger& Out)
	{
		int32 Count = 0;
		if (!R.ReadCount(Count, NameBytes + 4 + 8) || Count > MaxBatches)
		{
			return false;
		}
		Out.Batches.Reset(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FDAPerishableBatch Batch;
			if (!R.ReadName(Batch.ItemId) || !R.ReadI32(Batch.Count) || !ReadDouble(R, Batch.AcquiredWorldHours)
				|| Batch.ItemId.IsNone() || Batch.Count <= 0 || Batch.AcquiredWorldHours < 0.0)
			{
				return false;
			}
			Out.Batches.Add(Batch);
		}
		return true;
	}

	void WriteFloatTable(FDASaveWriter& W, const TMap<FName, TMap<FName, float>>& Table, bool bOnlySavedKeys)
	{
		TArray<FName> Outer = SortedKeys(Table);
		if (bOnlySavedKeys)
		{
			Outer.RemoveAll([](const FName& Key) { return !DALivelihoodKeys::IsSaved(Key); });
		}
		W.WriteI32(Outer.Num());
		for (const FName OuterKey : Outer)
		{
			const TMap<FName, float>& Inner = Table[OuterKey];
			const TArray<FName> InnerKeys = SortedKeys(Inner);
			W.WriteName(OuterKey);
			W.WriteI32(InnerKeys.Num());
			for (const FName InnerKey : InnerKeys)
			{
				W.WriteName(InnerKey);
				W.WriteFloat(Inner[InnerKey]);
			}
		}
	}

	bool ReadFloatTable(FDASaveReader& R, int32 MaxOuter, float Min, float Max, TMap<FName, TMap<FName, float>>& Out)
	{
		int32 OuterCount = 0;
		if (!R.ReadCount(OuterCount, NameBytes + 4) || OuterCount > MaxOuter)
		{
			return false;
		}
		for (int32 O = 0; O < OuterCount; ++O)
		{
			FName OuterKey;
			int32 InnerCount = 0;
			if (!R.ReadName(OuterKey) || OuterKey.IsNone() || Out.Contains(OuterKey) || !R.ReadCount(InnerCount, NameBytes + 4) || InnerCount > MaxFactions)
			{
				return false;
			}
			TMap<FName, float>& Inner = Out.Add(OuterKey);
			for (int32 I = 0; I < InnerCount; ++I)
			{
				FName InnerKey;
				float Value = 0.f;
				if (!R.ReadName(InnerKey) || InnerKey.IsNone() || Inner.Contains(InnerKey) || !R.ReadFloat(Value)
					|| !FMath::IsFinite(Value) || Value < Min || Value > Max)
				{
					return false;
				}
				Inner.Add(InnerKey, Value);
			}
		}
		return true;
	}
}

// ---- Hire ----

void DALivelihoodPersistence::WriteHire(const TArray<FDAHireContract>& Contracts, int64 NextContractId, TArray<uint8>& OutData)
{
	using namespace DALivelihoodPersistencePrivate;
	TArray<const FDAHireContract*> Saved;
	for (const FDAHireContract& Contract : Contracts)
	{
		if (DALivelihoodKeys::IsSaved(Contract.EmployerKey))
		{
			Saved.Add(&Contract);
		}
	}
	Saved.Sort([](const FDAHireContract& A, const FDAHireContract& B) { return A.ContractId < B.ContractId; });

	FDASaveWriter W;
	W.WriteI64(NextContractId);
	W.WriteI32(Saved.Num());
	for (const FDAHireContract* Contract : Saved)
	{
		W.WriteI64(Contract->ContractId);
		W.WriteName(Contract->EmployerKey);
		W.WriteI64(Contract->Npc.Value);
		W.WriteName(Contract->Role);
		W.WriteU8(static_cast<uint8>(Contract->Task));
		W.WriteI64(Contract->DailyWage);
		W.WriteI32(Contract->Days);
		WriteDouble(W, Contract->StartSimTime);
		WriteDouble(W, Contract->EndSimTime);
		WriteDouble(W, Contract->LabourAccountedSimTime);
		W.WriteI32(Contract->Owed.Num());
		for (const FDAItemAmount& Amount : Contract->Owed)
		{
			W.WriteName(Amount.GetItemId());
			W.WriteI32(Amount.Count);
		}
	}
	OutData = W.GetBuffer();
}

bool DALivelihoodPersistence::ReadHire(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDAHireContract>& OutContracts, int64& OutNextContractId, FString& OutError)
{
	using namespace DALivelihoodPersistencePrivate;
	if (SavedVersion != HireSectionVersion)
	{
		return Fail(OutError, TEXT("hire section is from an unknown version"));
	}
	FDASaveReader R(Data);
	int64 NextId = 0;
	int32 Count = 0;
	if (!R.ReadI64(NextId) || NextId < 1 || !R.ReadCount(Count, 8 + NameBytes + 8 + NameBytes + 1 + 8 + 4 + 8 * 3 + 4) || Count > MaxContracts)
	{
		return Fail(OutError, TEXT("hire section header is bad"));
	}
	TArray<FDAHireContract> Contracts;
	TSet<int64> Ids;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDAHireContract C;
		int64 NpcValue = 0;
		uint8 Task = 0;
		int32 OwedCount = 0;
		if (!R.ReadI64(C.ContractId) || !R.ReadName(C.EmployerKey) || !R.ReadI64(NpcValue) || !R.ReadName(C.Role) || !R.ReadU8(Task)
			|| !R.ReadI64(C.DailyWage) || !R.ReadI32(C.Days) || !ReadDouble(R, C.StartSimTime) || !ReadDouble(R, C.EndSimTime)
			|| !ReadDouble(R, C.LabourAccountedSimTime) || !R.ReadCount(OwedCount, NameBytes + 4) || OwedCount > MaxOwedPerContract)
		{
			return Fail(OutError, TEXT("hire contract is truncated"));
		}
		C.Npc = FDANpcId(NpcValue);
		if (C.ContractId < 1 || C.ContractId >= NextId || Ids.Contains(C.ContractId) || C.EmployerKey.IsNone() || !C.Npc.IsValid()
			|| Task > static_cast<uint8>(EDAHireTask::Guard) || C.DailyWage < 1 || C.Days < 1 || C.StartSimTime < 0.0
			|| C.EndSimTime < C.StartSimTime || C.LabourAccountedSimTime < C.StartSimTime)
		{
			return Fail(OutError, TEXT("hire contract has bad values"));
		}
		C.Task = static_cast<EDAHireTask>(Task);
		for (int32 O = 0; O < OwedCount; ++O)
		{
			FName ItemId;
			int32 ItemCount = 0;
			if (!R.ReadName(ItemId) || !R.ReadI32(ItemCount) || ItemId.IsNone() || ItemCount <= 0)
			{
				return Fail(OutError, TEXT("hire contract owes a bad item"));
			}
			C.Owed.Add(FDAItemAmount(ItemId, ItemCount));
		}
		Ids.Add(C.ContractId);
		Contracts.Add(MoveTemp(C));
	}
	if (!R.IsAtEnd())
	{
		return Fail(OutError, TEXT("hire section has extra bytes"));
	}
	OutContracts = MoveTemp(Contracts);
	OutNextContractId = NextId;
	return true;
}

// ---- Factions ----

void DALivelihoodPersistence::WriteFactions(const FDAFactionLedger& Ledger, const TMap<FString, double>& NextBattleWorldHours, TArray<uint8>& OutData)
{
	using namespace DALivelihoodPersistencePrivate;
	FDASaveWriter W;
	WriteFloatTable(W, Ledger.Standing, true);
	WriteFloatTable(W, Ledger.Influence, false);
	TArray<FString> Fronts;
	NextBattleWorldHours.GetKeys(Fronts);
	Fronts.Sort();
	W.WriteI32(Fronts.Num());
	for (const FString& Front : Fronts)
	{
		W.WriteString(Front);
		WriteDouble(W, NextBattleWorldHours[Front]);
	}
	OutData = W.GetBuffer();
}

bool DALivelihoodPersistence::ReadFactions(uint32 SavedVersion, const TArray<uint8>& Data, FDAFactionLedger& OutLedger, TMap<FString, double>& OutNextBattleWorldHours, FString& OutError)
{
	using namespace DALivelihoodPersistencePrivate;
	if (SavedVersion != FactionSectionVersion)
	{
		return Fail(OutError, TEXT("faction section is from an unknown version"));
	}
	FDASaveReader R(Data);
	FDAFactionLedger Ledger;
	Ledger.StandingCurve = OutLedger.StandingCurve;
	if (!ReadFloatTable(R, MaxPlayers, TNumericLimits<float>::Lowest(), TNumericLimits<float>::Max(), Ledger.Standing))
	{
		return Fail(OutError, TEXT("faction standing is bad"));
	}
	if (!ReadFloatTable(R, MaxRegions, 0.f, 100.f, Ledger.Influence))
	{
		return Fail(OutError, TEXT("region influence is bad"));
	}
	int32 FrontCount = 0;
	if (!R.ReadCount(FrontCount, 4 + 8) || FrontCount > MaxFronts)
	{
		return Fail(OutError, TEXT("war front schedule is bad"));
	}
	TMap<FString, double> Schedule;
	for (int32 Index = 0; Index < FrontCount; ++Index)
	{
		FString Front;
		double Hours = 0.0;
		if (!R.ReadString(Front) || Front.IsEmpty() || Schedule.Contains(Front) || !ReadDouble(R, Hours) || Hours < 0.0)
		{
			return Fail(OutError, TEXT("war front entry is bad"));
		}
		Schedule.Add(Front, Hours);
	}
	if (!R.IsAtEnd())
	{
		return Fail(OutError, TEXT("faction section has extra bytes"));
	}
	OutLedger = MoveTemp(Ledger);
	OutNextBattleWorldHours = MoveTemp(Schedule);
	return true;
}

// ---- Perishables ----

void DALivelihoodPersistence::WriteLedger(const FDAPerishableLedger& Ledger, TArray<uint8>& OutData)
{
	using namespace DALivelihoodPersistencePrivate;
	FDASaveWriter W;
	WriteLedgerBody(W, Ledger);
	OutData = W.GetBuffer();
}

bool DALivelihoodPersistence::ReadLedger(uint32 SavedVersion, const TArray<uint8>& Data, FDAPerishableLedger& OutLedger, FString& OutError)
{
	using namespace DALivelihoodPersistencePrivate;
	if (SavedVersion != PlayerPerishablesSectionVersion)
	{
		return Fail(OutError, TEXT("perishables section is from an unknown version"));
	}
	FDASaveReader R(Data);
	FDAPerishableLedger Ledger;
	if (!ReadLedgerBody(R, Ledger) || !R.IsAtEnd())
	{
		return Fail(OutError, TEXT("perishables section is bad"));
	}
	OutLedger = MoveTemp(Ledger);
	return true;
}

void DALivelihoodPersistence::WriteNpcLedgers(const TMap<FDANpcId, FDAPerishableLedger>& Ledgers, TArray<uint8>& OutData)
{
	using namespace DALivelihoodPersistencePrivate;
	TArray<FDANpcId> Ids;
	Ledgers.GetKeys(Ids);
	Ids.Sort([](const FDANpcId& A, const FDANpcId& B) { return A.Value < B.Value; });
	FDASaveWriter W;
	W.WriteI32(Ids.Num());
	for (const FDANpcId Id : Ids)
	{
		W.WriteI64(Id.Value);
		WriteLedgerBody(W, Ledgers[Id]);
	}
	OutData = W.GetBuffer();
}

bool DALivelihoodPersistence::ReadNpcLedgers(uint32 SavedVersion, const TArray<uint8>& Data, TMap<FDANpcId, FDAPerishableLedger>& OutLedgers, FString& OutError)
{
	using namespace DALivelihoodPersistencePrivate;
	if (SavedVersion != NpcPerishablesSectionVersion)
	{
		return Fail(OutError, TEXT("NPC perishables section is from an unknown version"));
	}
	FDASaveReader R(Data);
	int32 Count = 0;
	if (!R.ReadCount(Count, 8 + 4) || Count > MaxNpcLedgers)
	{
		return Fail(OutError, TEXT("NPC perishables header is bad"));
	}
	TMap<FDANpcId, FDAPerishableLedger> Ledgers;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		int64 Value = 0;
		FDAPerishableLedger Ledger;
		if (!R.ReadI64(Value) || !FDANpcId(Value).IsValid() || Ledgers.Contains(FDANpcId(Value)) || !ReadLedgerBody(R, Ledger))
		{
			return Fail(OutError, TEXT("NPC perishables entry is bad"));
		}
		Ledgers.Add(FDANpcId(Value), MoveTemp(Ledger));
	}
	if (!R.IsAtEnd())
	{
		return Fail(OutError, TEXT("NPC perishables section has extra bytes"));
	}
	OutLedgers = MoveTemp(Ledgers);
	return true;
}
