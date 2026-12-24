// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Crafting/DACraftingRuleTypes.h"
#include "Crafting/DACraftQuality.h"
#include "Crafting/DAQualityEffects.h"
#include "Crafting/DASoulRules.h"
#include "Engine/DeveloperSettings.h"
#include "Items/DAItemProvenance.h"
#include "DACraftingSettings.generated.h"

/**
 * Project Settings > Game > DarkAge Crafting. Saved to Config/DefaultGame.ini.
 * Private to DAGameplay (its DeveloperSettings dependency is private); everything else asks FDACraftingRules.
 * Server and clients must ship the same values: the crafting screen predicts from them, the server decides with them.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Crafting"))
class UDACraftingSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDACraftingSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Names, descriptions and extra recipes per kind of station. */
	UPROPERTY(Config, EditAnywhere, Category = "Stations", meta = (TitleProperty = "StationTag"))
	TArray<FDACraftingStationInfo> Stations;

	/** Switch recipes off, move them to another station, or change their skill gate and difficulty. */
	UPROPERTY(Config, EditAnywhere, Category = "Recipes", meta = (TitleProperty = "RecipeId"))
	TArray<FDARecipeRule> Recipes;

	/** Off = any player can make any recipe, whatever skill it asks for. */
	UPROPERTY(Config, EditAnywhere, Category = "Recipes")
	bool bEnforceSkillGates = true;

	/** The d20 quality roll: difficulty, bonus and tier weights. */
	UPROPERTY(Config, EditAnywhere, Category = "Quality", meta = (ShowOnlyInnerProperties))
	FDACraftQualityRules Quality;

	/** The asset holding the multipliers of each quality tier. Set, it replaces everything under Quality Effects. */
	UPROPERTY(Config, EditAnywhere, Category = "Quality Effects")
	TSoftObjectPtr<UDAQualityEffectsTable> QualityTable;

	/** What each quality tier does to damage, armour, durability, gathering and prices. Used while no Quality Table is picked. */
	UPROPERTY(Config, EditAnywhere, Category = "Quality Effects", meta = (ShowOnlyInnerProperties))
	FDAQualityEffects QualityEffects;

	/** The maker, place and quality kept on crafted gear. */
	UPROPERTY(Config, EditAnywhere, Category = "Maker's Marks", meta = (ShowOnlyInnerProperties))
	FDAMakersMarkRules MakersMarks;

	/** What crafted gear takes from the way its maker plays. Nothing reads it yet. */
	UPROPERTY(Config, EditAnywhere, Category = "Soul of the Maker")
	TSoftObjectPtr<UDASoulRulesAsset> SoulRules;

	/** The Quality Table's values, or QualityEffects when none is picked or it can't be loaded. */
	const FDAQualityEffects& ResolveQualityEffects() const;

	static const UDACraftingSettings& Get() { return *GetDefault<UDACraftingSettings>(); }
};
