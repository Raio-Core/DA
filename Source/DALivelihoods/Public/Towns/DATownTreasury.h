// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Economy/DACoinPurse.h"

/**
 * The common purse of each settlement. Market tax and listing fees go in; the guild that holds
 * the region takes its share out (FDATownTaxSource). Town projects
 * (stage 3 in Docs/TDD/15-Living-Towns.md) should spend through Withdraw. Plain data, kept by UDATownSubsystem.
 */
struct DALIVELIHOODS_API FDATownTreasury
{
	/** Pays in as much of Amount as the purse can hold (far above any real sum) and returns how much that was. */
	int64 Deposit(FName Town, int64 Amount);

	/** Takes Amount out. Fails, changing nothing, if the town has less. */
	bool Withdraw(FName Town, int64 Amount);

	int64 GetCoins(FName Town) const;
	int64 GetTotal() const;

	void Write(TArray<uint8>& OutData) const;
	/** All or nothing: on failure nothing changes and OutError says why. */
	bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);

	static const FName SectionId;
	static constexpr uint32 SectionVersion = 1;

private:
	TMap<FName, FDACoinPurse> Purses;
};
