// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Territory/DATerritoryTax.h"

class UDATownSubsystem;

/** Lets guilds tax the towns on their land out of the town treasuries. Handed to UDAGuildSubsystem by UDATownSubsystem. */
class DALIVELIHOODS_API FDATownTaxSource final : public IDATaxSource
{
public:
	explicit FDATownTaxSource(UDATownSubsystem& InTowns);

	/** The towns the territory's definition names, else every settlement standing on it. */
	virtual void GetTowns(FName TerritoryId, TArray<FName>& OutTowns) const override;
	virtual int64 GetCoins(FName Town) const override;
	virtual bool Take(FName Town, int64 Amount) override;
	virtual void GiveBack(FName Town, int64 Amount) override;

private:
	TWeakObjectPtr<UDATownSubsystem> Towns;
};
