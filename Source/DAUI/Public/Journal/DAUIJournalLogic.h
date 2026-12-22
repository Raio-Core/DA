// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Discovery/DADiscoveryLogic.h"

/** One place in the journal's list. */
struct DAUI_API FDAUIJournalRow
{
	FName PlaceId;
	FText Label;
	/** Found but not studied, or an unsolved riddle: there is still something to do. */
	bool bOpen = false;
};

/** One collection in the journal's list, with the places in it the player knows of. */
struct DAUI_API FDAUIJournalSection
{
	FName SetId;
	FText Heading;
	bool bDone = false;
	TArray<FDAUIJournalRow> Rows;
};

/** A banner across the top of the screen. */
struct DAUI_API FDAUIJournalBanner
{
	FText Title;
	FText Body;
	bool IsEmpty() const { return Title.IsEmpty(); }
};

/** What the journal says, worked out from plain data so it can be tested without a screen. */
namespace DAUIJournalLogic
{
	/** Every collection the player has any trace of. Nothing hints at places they know nothing about except the total. */
	DAUI_API TArray<FDAUIJournalSection> MakeSections(const FDADiscoveryCatalog& Catalog, const TArray<FDADiscoveryEntry>& Entries);

	/** Heading and text for the open page. Tells only what this player's State bits have earned. */
	DAUI_API void MakePage(const FDADiscoveryCatalog& Catalog, const FDADiscoveryEntry& Entry, FText& OutTitle, FText& OutBody);

	/** Empty for notices that need no banner. */
	DAUI_API FDAUIJournalBanner MakeBanner(const FDADiscoveryCatalog& Catalog, EDADiscoveryNotice Notice, FName Id, int32 Count);
}
