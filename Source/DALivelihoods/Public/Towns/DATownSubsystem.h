// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Towns/DATownLedger.h"
#include "Towns/DATownTreasury.h"
#include "Towns/DATownTypes.h"
#include "DATownSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FDATownsCountedSignature, const FDATownLedger& /*Ledger*/);

/**
 * Keeps the town ledger on the server: settlements register at begin play, and once per world day, at the settings'
 * CountHour, every town's people, food, goods, fields and deaths are counted from the live records.
 *
 * Server only: never created on a client, and nothing here is reachable from an RPC. Saved as the "DATowns" world section.
 * Also keeps each town's treasury, saved on its own as "DATownTreasuries".
 */
UCLASS()
class DALIVELIHOODS_API UDATownSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDATownSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Called by each ADASettlement. Keeps the history of a town that was loaded from a save. */
	bool RegisterTown(FName TownRegion, FName FactionId, const FDATownLand& Land);

	/** Records that People settled in Region just now. */
	bool MarkFounded(FName TownRegion, int32 People);

	/** Counts every town as it is this moment, without recording it. Regions with nothing in them are absent. */
	TMap<FName, FDATownCensus> CountNow() const;

	/** Replaces what a town has in store. */
	bool SetStore(FName TownRegion, const TMap<FName, int32>& Store) { return Ledger.SetStore(TownRegion, Store); }

	const FDATownLedger& GetLedger() const { return Ledger; }
	const FDATownRules& GetRules() const { return Rules; }

	/** Every town's common purse. Market stalls pay tax into it; anything a town pays for should come out of it. */
	const FDATownTreasury& GetTreasury() const { return Treasury; }
	FDATownTreasury& GetMutableTreasury() { return Treasury; }

	/** Fired after each daily count, once every town is up to date. What towns decide to do hangs off this. */
	FDATownsCountedSignature OnTownsCounted;

private:
	void CheckClock();

	FDATownLedger Ledger;
	FDATownTreasury Treasury;
	FDATownRules Rules;
	/** Count day at the last look; -1 until the first. A server started after today's hour waits for tomorrow's. */
	int64 LastSeenDay = -1;
	FTimerHandle CheckTimer;
};
