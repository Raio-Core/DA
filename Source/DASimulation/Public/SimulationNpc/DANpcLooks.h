// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "DASimulationSettings.h"
#include "DANpcLooks.generated.h"

/** One look as written in NpcLooks.json. Paths are plain strings so "{Body}" can be filled in per sex. */
USTRUCT()
struct DASIMULATION_API FDANpcLookJson
{
	GENERATED_BODY()

	UPROPERTY() FString Mesh;
	UPROPERTY() FString AnimClass;
	UPROPERTY() int32 Weight = 1;
	/** "Any", "Female" or "Male". */
	UPROPERTY() FString Sex = TEXT("Any");
	UPROPERTY() TArray<FString> Outfit;
};

USTRUCT()
struct DASIMULATION_API FDANpcLookRuleJson
{
	GENERATED_BODY()

	UPROPERTY() FString Faction;
	UPROPERTY() FString Role;
	UPROPERTY() TArray<FDANpcLookJson> Looks;
};

/**
 * Content/DarkAge/Data/NpcLooks.json. A look with Sex "Any" whose paths contain "{Body}" becomes two looks, one per
 * sex, with {Body} replaced by FemaleBody or MaleBody: packs that ship the same clothes for two bodies need one entry.
 */
USTRUCT()
struct DASIMULATION_API FDANpcLookFileJson
{
	GENERATED_BODY()

	UPROPERTY() FString FemaleBody = TEXT("Quinn");
	UPROPERTY() FString MaleBody = TEXT("Manny");
	UPROPERTY() TArray<FDANpcLookRuleJson> Rules;
};

/** What a body ends up wearing. */
struct DASIMULATION_API FDANpcResolvedLook
{
	TSoftObjectPtr<USkeletalMesh> Mesh;
	TSoftClassPtr<UAnimInstance> AnimClass;
	TArray<TSoftObjectPtr<USkeletalMesh>> Outfit;
};

/** Per-faction, per-trade NPC looks: the data file plus Project Settings, and the pure rules that pick one. */
struct DASIMULATION_API FDANpcLooks
{
	/** Parses NpcLooks.json text into rules. False (and OutError) if it is not the expected shape. */
	static bool ParseJson(const FString& Json, TArray<FDANpcLookRule>& OutRules, FString& OutError);

	/** Rules from Project Settings first, then the data file (read once and cached). */
	static const TArray<FDANpcLookRule>& GetRules();

	/** Drops the cached file so the next GetRules reads it again (tests, hot reload). */
	static void ResetCache();

	/**
	 * The look for one NPC: the most specific rule matching Faction and Role (faction+trade, trade, faction), then a
	 * look among its looks that fits Sex, weighted, picked from NpcId so it is the same on every machine. A look with no
	 * Mesh wears its clothes over the default body for that sex. No matching rule = a default body, no clothes.
	 */
	static FDANpcResolvedLook Resolve(const TArray<FDANpcLookRule>& Rules, const TArray<FDANpcBodyLook>& DefaultBodies,
		int64 NpcId, FName Faction, FName Role, EDANpcSex Sex);

	/** "Faction_Wyrdkin" and "Wyrdkin" are the same faction. */
	static FName NormalizeFaction(FName Faction);
};
