// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DATownTreasury.h"
#include "Persistence/DASaveCodec.h"

const FName FDATownTreasury::SectionId(TEXT("DATownTreasuries"));

int64 FDATownTreasury::Deposit(FName Town, int64 Amount)
{
	if (Town.IsNone() || Amount <= 0)
	{
		return 0;
	}
	FDACoinPurse& Purse = Purses.FindOrAdd(Town);
	const int64 Paid = FMath::Min(Amount, Purse.GetRoom());
	return Purse.Add(Paid) ? Paid : 0;
}

bool FDATownTreasury::Withdraw(FName Town, int64 Amount)
{
	FDACoinPurse* Purse = Purses.Find(Town);
	return Purse && Purse->Remove(Amount);
}

int64 FDATownTreasury::GetCoins(FName Town) const
{
	const FDACoinPurse* Purse = Purses.Find(Town);
	return Purse ? Purse->GetCoins() : 0;
}

int64 FDATownTreasury::GetTotal() const
{
	int64 Total = 0;
	for (const TPair<FName, FDACoinPurse>& Pair : Purses)
	{
		Total += Pair.Value.GetCoins();
	}
	return Total;
}

void FDATownTreasury::Write(TArray<uint8>& OutData) const
{
	TArray<FName> Towns;
	Purses.GetKeys(Towns);
	Towns.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	FDASaveWriter W;
	W.WriteI32(Towns.Num());
	for (const FName Town : Towns)
	{
		W.WriteName(Town);
		W.WriteI64(Purses[Town].GetCoins());
	}
	OutData = W.GetBuffer();
}

bool FDATownTreasury::Read(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError)
{
	if (SavedVersion != SectionVersion)
	{
		OutError = TEXT("town treasury section is from an unknown version");
		return false;
	}
	FDASaveReader R(Data);
	int32 Count = 0;
	if (!R.ReadCount(Count, 4 + 8))
	{
		OutError = TEXT("town treasury section has a bad count");
		return false;
	}
	TMap<FName, FDACoinPurse> Saved;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FName Town;
		int64 Coins = 0;
		if (!R.ReadName(Town) || !R.ReadI64(Coins) || Town.IsNone() || Saved.Contains(Town) || Coins < 0 || Coins > FDACoinPurse::MaxCoins)
		{
			OutError = TEXT("town treasury section has a bad town");
			return false;
		}
		Saved.Add(Town, FDACoinPurse(Coins));
	}
	if (!R.IsAtEnd())
	{
		OutError = TEXT("town treasury section has extra bytes");
		return false;
	}
	Purses = MoveTemp(Saved);
	return true;
}
