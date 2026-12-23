// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Merchant/DAMerchantPersistence.h"
#include "Economy/DACoinPurse.h"
#include "Items/DAItemProvenancePersistence.h"
#include "Persistence/DASaveCodec.h"


void DAMerchantPersistence::Write(const TMap<FString, FDAMerchantState>& Merchants, TArray<uint8>& OutData)
{
	// Sorted, so the same world always writes the same bytes.
	TArray<FString> Keys;
	Merchants.GetKeys(Keys);
	Keys.Sort();

	FDASaveWriter Writer;
	Writer.WriteU32(static_cast<uint32>(Keys.Num()));
	for (const FString& Key : Keys)
	{
		const FDAMerchantState& State = Merchants.FindChecked(Key);
		Writer.WriteString(Key);
		Writer.WriteI64(State.Coins);
		Writer.WriteFloat(static_cast<float>(State.IncomeProgress));
		Writer.WriteU32(static_cast<uint32>(State.Lines.Num()));
		for (const FDAMerchantLine& Line : State.Lines)
		{
			Writer.WriteName(Line.ItemId);
			Writer.WriteI32(Line.Stock);
			Writer.WriteFloat(static_cast<float>(Line.RestockProgress));
			Writer.WriteU32(static_cast<uint32>(Line.Marks.Num()));
			for (const FDAItemProvenance& Mark : Line.Marks)
			{
				DAItemProvenancePersistence::Write(Writer, Mark);
			}
		}
	}
	OutData = MoveTemp(Writer.GetBuffer());
}

bool DAMerchantPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, TMap<FString, FDAMerchantState>& OutMerchants, FString& OutError)
{
	OutMerchants.Reset();
	if (SavedVersion < 1 || SavedVersion > SectionVersion)
	{
		OutError = FString::Printf(TEXT("merchant section version %u is not known (newest known is %u)"), SavedVersion, SectionVersion);
		return false;
	}

	FDASaveReader Reader(Data);
	int32 NumMerchants = 0;
	// Smallest merchant: empty key (4) + coins (8) + progress (4) + line count (4).
	if (!Reader.ReadCount(NumMerchants, 20))
	{
		OutError = TEXT("merchant section: bad merchant count");
		return false;
	}
	TMap<FString, FDAMerchantState> Loaded;
	for (int32 MerchantIndex = 0; MerchantIndex < NumMerchants; ++MerchantIndex)
	{
		FString Key;
		FDAMerchantState State;
		float IncomeProgress = 0.f;
		int32 NumLines = 0;
		Reader.ReadString(Key);
		Reader.ReadI64(State.Coins);
		Reader.ReadFloat(IncomeProgress);
		// Smallest line: empty name (4) + stock (4) + progress (4), and from version 2 the mark count (4).
		if (!Reader.ReadCount(NumLines, SavedVersion >= 2 ? 16 : 12))
		{
			OutError = TEXT("merchant section: bad line count");
			return false;
		}
		for (int32 LineIndex = 0; LineIndex < NumLines; ++LineIndex)
		{
			FDAMerchantLine Line;
			float RestockProgress = 0.f;
			Reader.ReadName(Line.ItemId);
			Reader.ReadI32(Line.Stock);
			Reader.ReadFloat(RestockProgress);
			Line.RestockProgress = RestockProgress;
			int32 NumMarks = 0;
			if (SavedVersion >= 2 && !Reader.ReadCount(NumMarks, DAItemProvenancePersistence::MinBytes))
			{
				OutError = TEXT("merchant section: bad mark count");
				return false;
			}
			for (int32 MarkIndex = 0; MarkIndex < NumMarks; ++MarkIndex)
			{
				if (!DAItemProvenancePersistence::Read(Reader, Line.Marks.AddDefaulted_GetRef()))
				{
					OutError = TEXT("merchant section: a damaged maker's mark");
					return false;
				}
			}
			State.Lines.Add(MoveTemp(Line));
		}
		if (Reader.HasFailed())
		{
			OutError = TEXT("merchant section is cut short");
			return false;
		}
		if (Key.IsEmpty() || State.Coins < 0 || State.Coins > FDACoinPurse::MaxCoins
			|| State.Lines.ContainsByPredicate([](const FDAMerchantLine& Line) { return Line.ItemId.IsNone() || Line.Stock < 0 || Line.Marks.Num() > Line.Stock; }))
		{
			OutError = FString::Printf(TEXT("merchant section: record %d has impossible values"), MerchantIndex);
			return false;
		}
		if (Loaded.Contains(Key))
		{
			OutError = FString::Printf(TEXT("merchant section: %s appears twice"), *Key);
			return false;
		}
		State.IncomeProgress = FMath::Clamp(static_cast<double>(IncomeProgress), 0.0, 1.0);
		Loaded.Add(MoveTemp(Key), MoveTemp(State));
	}
	if (Reader.HasFailed() || !Reader.IsAtEnd())
	{
		OutError = TEXT("merchant section has trailing or missing bytes");
		return false;
	}
	OutMerchants = MoveTemp(Loaded);
	return true;
}
