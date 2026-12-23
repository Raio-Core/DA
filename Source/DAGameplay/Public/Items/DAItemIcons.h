// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPath.h"
#include "DAItemIcons.generated.h"

class UDAItemDefinition;
class UDARecipeDefinition;

/** One fallback rule: what to look for, and the texture to use. */
USTRUCT()
struct DAGAMEPLAY_API FDAItemIconRule
{
	GENERATED_BODY()

	/** The end of an item ID ("SmokedHam") or a gameplay tag ("Item.Material.Herb"), depending on the list. */
	UPROPERTY() FString Match;
	/** Texture name inside the table's TextureRoot. */
	UPROPERTY() FString Icon;
};

/**
 * Which pack texture each item and recipe shows (Content/DarkAge/Data/ItemIcons.json). Field names match the JSON keys.
 * The textures come from a purchased pack that is not in git, so a machine without it simply shows no icons.
 */
USTRUCT()
struct DAGAMEPLAY_API FDAItemIconTable
{
	GENERATED_BODY()

	/** Content folder holding every texture named below. */
	UPROPERTY() FString TextureRoot;
	/** Item ID to texture name. Beats every rule. */
	UPROPERTY() TMap<FString, FString> Items;
	/** By the end of the item ID, for goods that come in regional variants. First match wins. */
	UPROPERTY() TArray<FDAItemIconRule> ItemSuffixRules;
	/** By item tag (child tags match too), so new materials get a fitting picture. First match wins. */
	UPROPERTY() TArray<FDAItemIconRule> ItemTagRules;
	/** For recipes whose product has no icon: by the tag of the first output. First match wins. */
	UPROPERTY() TArray<FDAItemIconRule> RecipeOutputTagRules;
	/** For recipes nothing else matched. */
	UPROPERTY() FString RecipeDefault;
};

/** Fills in the Icon of item and recipe definitions that have none. An icon set on an asset always wins. */
namespace DAItemIcons
{
	/** False and OutError if Json is not an icon table. */
	DAGAMEPLAY_API bool ParseTable(const FString& Json, FDAItemIconTable& OutTable, FString& OutError);

	/** Reads the project's ItemIcons.json; empty (with a log line) if missing or bad. */
	DAGAMEPLAY_API FDAItemIconTable LoadProjectTable();

	/** The texture for an item: exact ID, then ID suffix, then tag. Null path if nothing matches. */
	DAGAMEPLAY_API FSoftObjectPath FindItemIcon(const FDAItemIconTable& Table, FName ItemId, const FGameplayTagContainer& ItemTags);

	/** The texture for a recipe whose product has no icon of its own. OutputTags are the first output's item tags. */
	DAGAMEPLAY_API FSoftObjectPath FindRecipeIcon(const FDAItemIconTable& Table, const FGameplayTagContainer& OutputTags);

	/**
	 * Gives every item without an icon its table texture, then every recipe without one its first output's icon, or a
	 * recipe page if the output has none. TextureExists is asked once per texture package; missing ones are left unset.
	 */
	DAGAMEPLAY_API void Apply(const FDAItemIconTable& Table, const TMap<FName, TObjectPtr<UDAItemDefinition>>& Items,
		const TMap<FName, TObjectPtr<UDARecipeDefinition>>& Recipes, TFunctionRef<bool(const FString& PackageName)> TextureExists);
}
