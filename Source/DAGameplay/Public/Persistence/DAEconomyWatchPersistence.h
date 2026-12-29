// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Economy/DAEconomyAudit.h"
#include "Economy/DAMarketStabiliser.h"
#include "Economy/DATradeWatch.h"

/** Everything the economy watch keeps across a restart, as plain data. */
struct DAGAMEPLAY_API FDAEconomyWatchSave
{
	/** The economy's own clock (seconds), which keeps counting across restarts so decay and flag times stay true. */
	double Clock = 0.0;
	/** Journal balances: asset -> holder -> balance since the last rebase, and lifetime postings. */
	TMap<FName, TMap<FName, int64>> Balances;
	int64 LifetimePostings = 0;
	/** What the measured holders held at the last rebase. */
	TMap<FName, int64> Baseline;
	TArray<FDAEconomyFlag> Flags;
	TMap<FString, FDATradePairStats> Pairs;
	TMap<FString, FDATradeMarketStats> Markets;
	float FeeScale = 1.f;
	FDACaravanState Caravans;
};

/**
 * Saves and loads the economy watch as one world section ("DAEconomyWatch"): journal balances and the audit baseline
 * (so reconciliation carries on across a restart instead of starting blind), flags, the trade watch's pairs and fair
 * prices, the fee controller's scale and the caravan guild.
 *
 * Reading checks every count and value before anything is replaced; a damaged section is refused whole.
 */
namespace DAEconomyWatchPersistence
{
	inline const FName SectionId = TEXT("DAEconomyWatch");
	constexpr uint32 SectionVersion = 1;

	/** Caps on what reading accepts, so a damaged count can't ask for a huge allocation. */
	constexpr int32 MaxEntries = 1000000;

	DAGAMEPLAY_API void Write(const FDAEconomyWatchSave& Save, TArray<uint8>& OutData);
	DAGAMEPLAY_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAEconomyWatchSave& OutSave, FString& OutError);
}
