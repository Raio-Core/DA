// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Battles/DABattleTypes.h"
#include "Hire/DAHireRules.h"
#include "Perishables/DAPerishables.h"

class APlayerState;

/** Who a player is to livelihood records: the same stable key saving and the market use. */
namespace DALivelihoodKeys
{
	/** The player's online-ID key, or a per-session fallback key when they have none. None for null. */
	DALIVELIHOODS_API FName PlayerKey(const APlayerState* PlayerState);

	/** True if records keyed by Key may be saved (not a per-session fallback). */
	DALIVELIHOODS_API bool IsSaved(FName Key);
}

/**
 * Livelihood sections of the server's world checkpoint and player files. Plain data in and out, no world or actor.
 * Writing is deterministic (sorted), reading checks every value before anything is applied, and on failure the
 * outputs are untouched. Bump a section's version and add a migration when its layout changes.
 *
 *   World "DAHireContracts"   every hire contract whose employer has a stable key
 *   World "DAFactions"        player standing, region influence, the next battle on each war front
 *   World "DANpcPerishables"  NPC stock spoilage ledgers (used when bSpoilNpcStock is on)
 *   Player "DAPerishables"    the player's own spoilage ledger, saved and loaded with their inventory
 */
namespace DALivelihoodPersistence
{
	inline const FName HireSectionId = TEXT("DAHireContracts");
	constexpr uint32 HireSectionVersion = 1;

	inline const FName FactionSectionId = TEXT("DAFactions");
	constexpr uint32 FactionSectionVersion = 1;

	inline const FName NpcPerishablesSectionId = TEXT("DANpcPerishables");
	constexpr uint32 NpcPerishablesSectionVersion = 1;

	inline const FName PlayerPerishablesSectionId = TEXT("DAPerishables");
	constexpr uint32 PlayerPerishablesSectionVersion = 1;

	/** Contracts of employers without a stable key are left out: their key means nothing after a restart. */
	DALIVELIHOODS_API void WriteHire(const TArray<FDAHireContract>& Contracts, int64 NextContractId, TArray<uint8>& OutData);
	DALIVELIHOODS_API bool ReadHire(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDAHireContract>& OutContracts, int64& OutNextContractId, FString& OutError);

	DALIVELIHOODS_API void WriteFactions(const FDAFactionLedger& Ledger, const TMap<FString, double>& NextBattleWorldHours, TArray<uint8>& OutData);
	DALIVELIHOODS_API bool ReadFactions(uint32 SavedVersion, const TArray<uint8>& Data, FDAFactionLedger& OutLedger, TMap<FString, double>& OutNextBattleWorldHours, FString& OutError);

	DALIVELIHOODS_API void WriteLedger(const FDAPerishableLedger& Ledger, TArray<uint8>& OutData);
	DALIVELIHOODS_API bool ReadLedger(uint32 SavedVersion, const TArray<uint8>& Data, FDAPerishableLedger& OutLedger, FString& OutError);

	DALIVELIHOODS_API void WriteNpcLedgers(const TMap<FDANpcId, FDAPerishableLedger>& Ledgers, TArray<uint8>& OutData);
	DALIVELIHOODS_API bool ReadNpcLedgers(uint32 SavedVersion, const TArray<uint8>& Data, TMap<FDANpcId, FDAPerishableLedger>& OutLedgers, FString& OutError);
}
