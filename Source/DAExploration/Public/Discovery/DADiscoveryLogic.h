// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Discovery/DADiscoveryTypes.h"

/** Every place and collection, with lookups. Plain data; one shared read-only copy comes from the project's file. */
class DAEXPLORATION_API FDADiscoveryCatalog
{
public:
	/** Content/DarkAge/Data/Discoveries.json, read once on first use. Empty (with a log line) if missing or bad. */
	static const FDADiscoveryCatalog& Get();

	/** False, with a reason and Out empty, if the text is not a valid discoveries file. */
	static bool ParseJson(const FString& Json, FDADiscoveryCatalog& Out, FString& OutError);

	/** Takes over File if it passes the same checks as ParseJson. */
	static bool Build(FDADiscoveryFile&& File, FDADiscoveryCatalog& Out, FString& OutError);

	const FDADiscoveryPlace* FindPlace(FName Id) const;
	const FDADiscoverySet* FindSet(FName Id) const;

	/** A marker placed by hand in the level, or the real ground height, wins over the planned position. */
	void MovePlace(FName Id, const FVector& Location);

	const TArray<FDADiscoveryPlace>& GetPlaces() const { return Places; }
	const TArray<FDADiscoverySet>& GetSets() const { return Sets; }
	const FString& GetMap() const { return Map; }

private:
	FString Map;
	TArray<FDADiscoverySet> Sets;
	TArray<FDADiscoveryPlace> Places;
	TMap<FName, int32> PlaceIndex;
	TMap<FName, int32> SetIndex;
};

/** What one player has found. Server state, saved with the player. */
struct DAEXPLORATION_API FDADiscoveryRecord
{
	/** Place to DADiscoveryState bits. Places a later version removed are kept, in case they come back. */
	TMap<FName, uint8> States;
	/** Collections already rewarded, so adding places to one later never pays it twice. */
	TArray<FName> PaidSets;

	uint8 Get(FName Id) const;
	bool Has(FName Id, uint8 Bits) const { return (Get(Id) & Bits) != 0; }
	/** Adds bits. True if any of them were new. */
	bool Add(FName Id, uint8 Bits);
};

enum class EDAStudyResult : uint8
{
	Ok,
	UnknownPlace,
	/** Nothing to see here, for someone without the riddle. */
	NeedsLead,
	NeedsTool,
	AlreadyStudied,
};

/** Everything studying a place would change. Nothing has changed until the caller keeps Record and gives Items. */
struct DAEXPLORATION_API FDAStudyOutcome
{
	EDAStudyResult Result = EDAStudyResult::UnknownPlace;
	FDADiscoveryRecord Record;
	/** Finds plus any collection keepsakes, one entry per item. */
	TArray<FDADiscoveryFind> Items;
	TArray<FName> NewLeads;
	TArray<FName> NewPins;
	TArray<FName> DoneSets;
};

/** The rules of exploring, as pure functions over plain data. Only the server calls the ones that lead to changes. */
struct DAEXPLORATION_API FDADiscoveryLogic
{
	/** Places not found yet that somebody standing at Where has just found. */
	static TArray<FName> FindInReach(const FDADiscoveryCatalog& Catalog, const FDADiscoveryRecord& Record, const FVector& Where);

	/** The nearest place within Metres whose riddle the player holds and which they have not found. None if there is none. */
	static FName NearestLead(const FDADiscoveryCatalog& Catalog, const FDADiscoveryRecord& Record, const FVector& Where, float Metres);

	/** Works out what studying a place gives. Does not check distance: the interaction already did. */
	static FDAStudyOutcome Study(const FDADiscoveryCatalog& Catalog, const FDADiscoveryRecord& Record, FName Id, bool bHasDiggingTool);

	/** How many places of a collection have been studied, out of how many. */
	static int32 CountStudied(const FDADiscoveryCatalog& Catalog, const FDADiscoveryRecord& Record, FName SetId, int32& OutTotal);

	/** The journal a player is allowed to see: nothing about places they have no trace of. */
	static TArray<FDADiscoveryEntry> MakeView(const FDADiscoveryCatalog& Catalog, const FDADiscoveryRecord& Record, const TMap<FName, FString>& FirstFinders);
};
