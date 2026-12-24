// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Character/DACharacterTypes.h"
#include "Skills/DASkillLogic.h"

/**
 * The rules of character creation as plain functions, shared by the server (which decides), the creation screen
 * (which can warn early) and the tests. Choices come from Content/DarkAge/Data/CharacterCreation.json.
 */
struct DAGAMEPLAY_API FDACharacterCreation
{
	static constexpr int32 MinNameLength = 3;
	static constexpr int32 MaxNameLength = 20;
	/** Most look choices a request or a save may hold; anything longer is hostile or damaged. */
	static constexpr int32 MaxChoices = 32;

	/** The shipped file, read once. Empty lists (and a logged error) if it is missing or damaged. */
	static const FDACharacterCreationData& GetData();

	static bool ParseJson(const FString& Json, FDACharacterCreationData& Out, FString& OutError);

	/** Mistakes in the data, one per line; empty if it is sound. */
	static TArray<FString> FindDataProblems(const FDACharacterCreationData& Data);

	// ---- Names ----

	/**
	 * Letters (English and Western European), with single spaces, hyphens or apostrophes between them, at most two.
	 * Other alphabets are refused for now because look-alike letters make impersonation easy.
	 */
	static bool IsNameAllowed(const FString& CharacterName);

	/** What makes two names the same: lower case, without spaces, hyphens or apostrophes. */
	static FString MakeNameKey(const FString& CharacterName);

	static bool IsNameReserved(const FDACharacterCreationData& Data, const FString& CharacterName);

	// ---- Looks ----

	static bool IsOptionOpen(const FDALookOptionDef& Option, FName Homeland);

	/** The first open option of every slot, at normal height. */
	static FDACharacterLook MakeDefaultLook(const FDACharacterCreationData& Data, FName Homeland, EDACharacterSex Sex);

	/** What somebody without a character looks like: homeland and sex follow from the seed, so every machine shows the same person. */
	static FDACharacterLook MakeStrangerLook(const FDACharacterCreationData& Data, uint32 Seed);

	/** For requests: false if anything is unknown, repeated, out of range or closed to the homeland. */
	static bool IsLookAllowed(const FDACharacterCreationData& Data, FName Homeland, const FDACharacterLook& Look);

	/**
	 * Puts choices in slot order and fills the gaps with defaults. Choices that no longer exist are replaced too, so
	 * a character saved before an option was removed still loads.
	 */
	static FDACharacterLook CompleteLook(const FDACharacterCreationData& Data, FName Homeland, const FDACharacterLook& Look);

	/** Bodies for the look, best first. */
	static TArray<const FDACharacterBodyDef*> FindBodies(const FDACharacterCreationData& Data, const FDACharacterLook& Look);

	/** Every mesh worn over Body: its own parts, the starting clothes and the chosen options. */
	static TArray<FString> FindPieces(const FDACharacterCreationData& Data, const FDACharacterBodyDef& Body, const FDACharacterLook& Look);

	/** Reads "Male Height=103 Cloak=Cloak_Wolf" for the test console commands. Unchecked, like any request. */
	static FDACharacterLook ParseLookArgs(TConstArrayView<FString> Args);

	// ---- Skills ----

	/** Raises the homeland's skills by HomelandSkillLevels, never past a skill's top level or the total cap. */
	static void ApplyHomelandSkills(const FDACharacterCreationData& Data, const FDAHomelandDef& Homeland,
		const FDASkillCatalog& Catalog, const FDASkillRules& Rules, FDASkillSet& InOutSkills);
};

/** Which player holds which character name. Plain data, owned by UDACharacterSubsystem on the server. */
class DAGAMEPLAY_API FDACharacterNames
{
public:
	struct FClaim
	{
		/** The player's stable ID (FDATraderId key). */
		FString PlayerKey;
		/** False for a player whose ID only lasts this session: their claim is never saved. */
		bool bSaved = true;
	};

	/** True if the name was free or already this player's. */
	bool Claim(const FString& CharacterName, const FString& PlayerKey, bool bSaved);

	/** Frees the name if this player holds it. */
	void Release(const FString& CharacterName, const FString& PlayerKey);

	bool IsHeldByOther(const FString& CharacterName, const FString& PlayerKey) const;

	/** By name key (FDACharacterCreation::MakeNameKey). */
	const TMap<FString, FClaim>& GetClaims() const { return Claims; }

private:
	TMap<FString, FClaim> Claims;
};
