// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Crafting/DACraftQuality.h"
#include "Interaction/DAServerInteraction.h"
#include "Loot/DALootRules.h"
#include "Merchant/DAMerchantTypes.h"

struct FDAItemProvenance;

/** Player-facing words for the first loop's answers. */
namespace DAUILoopText
{
	/** An item's display name from the catalog, or its ID. */
	DAUI_API FText ItemName(const UObject* WorldContext, FName ItemId);

	/** A recipe's display name from the catalog, or its ID. */
	DAUI_API FText RecipeName(const UObject* WorldContext, FName RecipeId);

	/** "Crude", "Sound", "Fine", "Masterwork". */
	DAUI_API FText QualityTier(EDACraftQualityTier Tier);

	/** Who made an item, where, how well, and what has happened to it since, one line each. Empty for an unmarked item. */
	DAUI_API FText MakersMark(const FDAItemProvenance& Mark);

	/** The line a finished craft gets: how it came out and the roll behind it. */
	DAUI_API FText QualityRoll(const FText& Recipe, const FDACraftQualityRoll& Roll);

	DAUI_API FText MerchantResult(EDAMerchantResult Result);
	DAUI_API FText LootResult(EDALootResult Result);

	/** Empty for results that need no message (Ok, and TooFrequent while a player holds the key). */
	DAUI_API FText InteractResult(EDAInteractResult Result);
}
