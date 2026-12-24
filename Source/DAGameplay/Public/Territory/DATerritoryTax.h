// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DATerritoryTax.generated.h"

struct FDAGuildRoster;
struct FDATerritoryEvent;
struct FDATerritoryMap;

/** What a guild takes from the towns on its land. The coin is moved, never made: a town with an empty purse pays nothing. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDATaxRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxes")
	bool bTaxes = true;

	/** Real seconds between collections, counted on the UTC clock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxes", meta = (ClampMin = "60", Units = "s"))
	int64 IntervalSeconds = 3600;

	/** Share of a town's purse taken each time, rounded down to whole pence. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxes", meta = (ClampMin = "0.0", ClampMax = "100.0", Units = "Percent"))
	double TaxPercent = 1.0;

	/** Coin a town always keeps, in pence. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxes", meta = (ClampMin = "0"))
	int64 LeftForTown = 0;

	/** Towns pay nothing while a siege is being fought over their region. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taxes")
	bool bPauseDuringSiege = true;

	int64 GetDue(int64 Purse) const;
};

/** Where the coin comes from. Town purses live in a module above this one, which hands one of these to UDAGuildSubsystem. */
class DAGAMEPLAY_API IDATaxSource
{
public:
	virtual ~IDATaxSource() = default;

	virtual void GetTowns(FName TerritoryId, TArray<FName>& OutTowns) const = 0;
	virtual int64 GetCoins(FName Town) const = 0;
	/** All or nothing. */
	virtual bool Take(FName Town, int64 Amount) = 0;
	virtual void GiveBack(FName Town, int64 Amount) = 0;
};

struct DAGAMEPLAY_API FDATerritoryTax
{
	/** One collection in every owned region. No town pays twice, even if two regions name it. Returns the coin moved. */
	static int64 Collect(IDATaxSource& Source, const FDATerritoryMap& Map, FDAGuildRoster& Roster, const FDATaxRules& Rules,
		TArray<FDATerritoryEvent>* OutEvents = nullptr);
};
