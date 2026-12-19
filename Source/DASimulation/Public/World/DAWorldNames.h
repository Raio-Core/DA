// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAWorldNames.generated.h"

/** One power as World.json names it. */
USTRUCT()
struct DASIMULATION_API FDAWorldFactionRow
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	/** "the Hearthcrown". */
	UPROPERTY() FString Name;
	/** "Hearthcrown", as in "a Hearthcrown soldier". */
	UPROPERTY() FString Adjective;
};

/** One land or settlement region as World.json names it. */
USTRUCT()
struct DASIMULATION_API FDAWorldRegionRow
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	/** "the Great Marsh", "Kingshearth". */
	UPROPERTY() FString Name;
};

/** The parts of Content/DarkAge/Data/World.json that name things. Other fields in the file are ignored. */
USTRUCT()
struct DASIMULATION_API FDAWorldFile
{
	GENERATED_BODY()

	UPROPERTY() TArray<FDAWorldFactionRow> Factions;
	UPROPERTY() TArray<FDAWorldRegionRow> Regions;
};

/**
 * Display names for faction and region IDs, so players read "the Great Marsh" and "the Hearthcrown" and never
 * "Region_GreatMarsh" or "Faction_EmberCrown". Names come from World.json (the imported world content); an ID the
 * file does not know is made readable instead ("Region_OldMill" -> "Old Mill"). IDs never change, so saves, the war
 * map and standing keep working when a name is changed in the data.
 */
class DASIMULATION_API FDAWorldNames
{
public:
	/** The names from Content/DarkAge/Data/World.json, read once on first use. Empty (all fallbacks) if the file is missing. */
	static const FDAWorldNames& Get();

	/** Fills Out from World.json text. False (and Out empty) if the text is not a World.json object. */
	static bool ParseJson(const FString& Json, FDAWorldNames& Out, FString& OutError);

	/** "the Great Marsh", or a readable form of the ID. Empty for None. */
	FString RegionName(FName RegionId) const;

	/** "the Hearthcrown", or a readable form of the ID. Empty for None. */
	FString FactionName(FName FactionId) const;

	/** "Hearthcrown", or a readable form of the ID. Empty for None. */
	FString FactionAdjective(FName FactionId) const;

	/** FactionName with its first letter capitalised, for the start of a sentence: "The Hearthcrown held the field". */
	FString FactionNameAtStart(FName FactionId) const;

	/**
	 * An ID made readable: known prefixes (Region_, MarketRegion_, Faction_, Settlement_) dropped, underscores to
	 * spaces and words split at capitals. "Region_GreatMarsh" -> "Great Marsh", "Faction_EmberCrown" -> "Ember Crown".
	 */
	static FString ReadableId(FName Id);

	/** First letter upper case: "the Hearthcrown" -> "The Hearthcrown". */
	static FString Capitalise(const FString& Text);

	int32 NumRegions() const { return Regions.Num(); }
	int32 NumFactions() const { return Factions.Num(); }

private:
	TMap<FName, FString> Regions;
	TMap<FName, FString> Factions;
	TMap<FName, FString> Adjectives;
};
