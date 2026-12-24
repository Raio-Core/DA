// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DABountyPayouts.h"
#include "Infamy/DAInfamyLedger.h"

/**
 * Saves and loads infamy and bounties as one world section ("DAInfamy"): every player's infamy record, the bounty
 * board (player bounties hold real escrowed coin), the anti-abuse histories, and the bounty payments still owed to
 * players. The section goes into the same atomic world checkpoint as the online players' wallets, so a coin that
 * left a funder's wallet for the board is saved on exactly one side of that move.
 *
 * Times on the server clock (world seconds) restart at zero with every server start, so they are saved relative to
 * the moment of saving and rebased onto the clock at load. A bounty with 2 days left still has 2 days left.
 * Live fights (self-defence) are not saved: every player is disconnected by a restart, so those fights are over.
 * Pending crimes (kills nobody reported yet) are saved, with their expiry rebased like a bounty's.
 *
 * Reading checks everything before it touches the live data: keys, ids, one automatic bounty per target, escrow
 * only on player bounties, no negative or non-finite numbers, no coin total that overflows. A section that fails
 * any check is refused whole and the server keeps what it has (the persistence layer carries the original bytes
 * forward untouched, so nothing is lost while someone fixes it).
 */
namespace DAInfamyPersistence
{
	/** World section id and layout version. Bump the version and add a migration when the layout changes. */
	inline const FName SectionId = TEXT("DAInfamy");
	/**
	 * 2 added pending crimes (kills nobody reported yet); 3 added infamy per faction land and sentences being served;
	 * 4 added kinds of crime (on pending crimes and per land), sentence details (what for, activity, time cut) and
	 * criminal histories; 5 added prison life (escape counts on histories; the guards' alertness, time at the current activity and the
	 * tables' memory of a streak on sentences); 6 added the site holding each sentence and gear lockers. Older sections still load:
	 * no pending crimes or sentences, their infamy counts as earned in no one's land, pending crimes are murders (only
	 * kills were crimes), other crime kinds are Unknown, and nobody has escaped.
	 */
	constexpr uint32 SectionVersion = 6;

	/** Longest list accepted when reading, so a damaged count can't cause a huge allocation. */
	constexpr int32 MaxEntries = 1000000;

	/** Writes Ledger and Payouts.Owed, with times relative to Now. Deterministic: the same data gives the same bytes. */
	DAGAMEPLAY_API void Write(const FDAInfamyLedger& Ledger, const FDABountyPayouts& Payouts, double Now, TArray<uint8>& OutData);

	/** Writes an older layout (1, 2 or 3) instead of the current one. For tests that older saves still load. */
	DAGAMEPLAY_API void WriteAsVersion(const FDAInfamyLedger& Ledger, const FDABountyPayouts& Payouts, double Now, uint32 Version,
		TArray<uint8>& OutData);

	/**
	 * Reads a section, rebasing saved times onto Now. On success OutLedger and OutPayouts hold the saved state. On
	 * failure they are untouched and OutError says why.
	 */
	DAGAMEPLAY_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, double Now, FDAInfamyLedger& OutLedger, FDABountyPayouts& OutPayouts,
		FString& OutError);

	/** Coins held for players: board escrow plus owed payments. What a save must carry for coin to be conserved. */
	DAGAMEPLAY_API int64 CoinsHeld(const FDAInfamyLedger& Ledger, const FDABountyPayouts& Payouts);
}
