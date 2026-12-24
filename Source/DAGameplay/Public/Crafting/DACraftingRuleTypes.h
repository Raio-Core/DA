// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "DACraftingRuleTypes.generated.h"

/** One kind of station, as designers describe it in Project Settings > DarkAge Crafting. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACraftingStationInfo
{
	GENERATED_BODY()

	/** A more specific station (Station.Forge.Master) uses its parent's entry unless it has one of its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (Categories = "Station"))
	FGameplayTag StationTag;

	/** The prompt and the window title. A name set on the placed station wins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	FText DisplayName;

	/** One line under the title. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (MultiLine = "true"))
	FText Description;

	/** Recipe IDs this station can make on top of the ones that name it, for example a camp forge that also cooks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	TArray<FName> ExtraRecipes;

	/** Also list the recipes made by hand anywhere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	bool bListHandRecipes = true;
};

/** Changes to one recipe without making an asset for it. Wins over the recipe asset and the code presets. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDARecipeRule
{
	GENERATED_BODY()

	/** For example Recipe_SteelSword. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	FName RecipeId;

	/** Off = players can't see or craft it. NPCs still can. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	bool bOverrideStation = false;

	/** Empty = made by hand anywhere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (Categories = "Station", EditCondition = "bOverrideStation"))
	FGameplayTag StationTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	bool bOverrideSkill = false;

	/** For example Skill_Smithing. Empty = anyone can make it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (EditCondition = "bOverrideSkill"))
	FName RequiredSkill;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (EditCondition = "bOverrideSkill", ClampMin = "0", UIMax = "100"))
	int32 RequiredSkillLevel = 0;

	/** What the quality roll has to reach. 0 = the recipe's own, or the formula. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (ClampMin = "0", UIMax = "30"))
	int32 QualityDifficulty = 0;
};

/** The skill and level a player needs to start a recipe. No skill = anyone. */
struct DAGAMEPLAY_API FDACraftSkillGate
{
	FName Skill;
	int32 Level = 0;
};
