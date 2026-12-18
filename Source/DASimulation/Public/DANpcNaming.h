// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "DANpcNaming.generated.h"

class UDANpcArchetype;
struct FDANpcSimContext;
struct FDANpcSpawnParams;

/** Whose family name a child takes. */
UENUM(BlueprintType)
enum class EDASurnameRule : uint8
{
	/** The father's (or, if only one parent is known, that parent's). */
	FromFather,
	FromMother,
	/** Either parent, picked from the world seed so the same child always gets the same name. */
	Either,
};

/**
 * The names of one culture: given names by sex, family names, how a family name is handed down, and the words
 * used in titles. Profiles come from world content (Naming.json, all ten factions);
 * small built-in lists cover the five original factions if that file is missing; UDASimulationSettings can replace any of them.
 * Names are proper nouns and stay as plain strings; title words are plain strings too until text localisation is needed.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANamingProfile
{
	GENERATED_BODY()

	/** Matches UDANpcArchetype::FactionId, e.g. "Faction_Wyrdkin" (the Barrow Clans; IDs predate the display names). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Naming")
	FName Faction;

	/** How the faction reads in a title: "Barrow" in "Barrow tanner". Empty = left out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Naming")
	FString FactionAdjective;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Naming")
	TArray<FString> FemaleNames;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Naming")
	TArray<FString> MaleNames;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Naming")
	TArray<FString> FamilyNames;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Naming")
	EDASurnameRule SurnameRule = EDASurnameRule::FromFather;

	/** Title word for NPCs of Journeyman standing, lower case. Empty = left out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Naming")
	FString JourneymanWord = TEXT("journeyman");

	/** Title word for NPCs of Master standing, lower case. Empty = left out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Naming")
	FString MasterWord = TEXT("master");
};

/**
 * Generates NPC names and titles. Plain C++, deterministic: a name depends only on the world seed, the NPC's ID,
 * the faction's profile and the parents' names, so a replayed world names everyone the same.
 * Server only in practice: it runs inside FDANpcSimulation::AddNpc.
 */
class DASIMULATION_API FDANpcNaming
{
public:
	/** The profile for Faction: an override if one matches, else the built-in, else the generic one. Never null. */
	static const FDANamingProfile& FindProfile(const TArray<FDANamingProfile>* Overrides, FName Faction);

	/** The generic profile, used for NPCs with no faction or a faction nobody wrote names for. */
	static const FDANamingProfile& GetGenericProfile();

	/** Built-in profile for a faction, or null. */
	static const FDANamingProfile* FindBuiltInProfile(FName Faction);

	/**
	 * Fills Npc's name, sex, faction and standing. Npc.Id must be set. Parents named in Params.Family are looked up
	 * with FindNpc; the child takes a parent's family name by the profile's rule (a sibling's if there is no
	 * named parent), and a new family name is generated only when there is nobody to inherit from.
	 * A DisplayName in Params is used as written.
	 */
	static void AssignIdentity(FDANpcRecord& Npc, const FDANpcSpawnParams& Params, const UDANpcArchetype& Archetype,
		const FDANpcSimContext& Context, TFunctionRef<const FDANpcRecord*(FDANpcId)> FindNpc);

	/**
	 * World content: Content/DarkAge/Data/Naming.json, an array of profiles written with FDANamingProfile's field names
	 * (generated from the world pack by scripts/data/import_world_pack.py). Entries with no Faction are dropped.
	 * Returns false and sets OutError if the text is not a JSON array of profiles.
	 */
	static bool ParseProfilesJson(const FString& Json, TArray<FDANamingProfile>& OutProfiles, FString& OutError);

	/** Reads the project's Naming.json. Empty (and a warning) if it is missing or bad, so the built-ins take over. */
	static TArray<FDANamingProfile> LoadDataProfiles();

	/** The data profiles, with each profile from Project Settings replacing the data profile of the same faction. */
	static TArray<FDANamingProfile> MergeProfiles(const TArray<FDANamingProfile>& DataProfiles, const TArray<FDANamingProfile>& SettingsProfiles);

	/** "Edda Wainwright". Either part may be empty. */
	static FString MakeFullName(const FString& Given, const FString& Family);

	/**
	 * "Edda Wainwright, Wyrdkin tanner": the name, then faction, standing word and role. Archetype may be null
	 * (the role is then left out). Parts that are empty are skipped.
	 */
	static FString MakeTitle(const FDANpcRecord& Npc, const UDANpcArchetype* Archetype, const FDANamingProfile& Profile);
};
