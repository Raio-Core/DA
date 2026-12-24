// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "UObject/PrimaryAssetId.h"
#include "DAItemTypes.generated.h"

class UDAItemDefinition;
class UDARecipeDefinition;

/** An amount of one kind of item, by ID. Used by recipes, loot tables, trades and the NPC economy. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAItemAmount
{
	GENERATED_BODY()

	FDAItemAmount() = default;
	FDAItemAmount(FName InItemId, int32 InCount)
		: Item(FPrimaryAssetType(TEXT("DAItem")), InItemId), Count(InCount)
	{
	}

	/** Picked from DAItem assets; only the ID is stored, so nothing is loaded. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (AllowedTypes = "DAItem"))
	FPrimaryAssetId Item;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = "1", UIMin = "1"))
	int32 Count = 1;

	FName GetItemId() const { return Item.PrimaryAssetName; }
};

/** Why an inventory operation did or did not happen. Every failed operation leaves the inventory untouched. */
UENUM(BlueprintType)
enum class EDAInventoryResult : uint8
{
	Success,
	/** The item ID is not a known item definition. */
	UnknownItem,
	/** A count was zero, negative or too large. */
	InvalidCount,
	/** A slot index was out of range, or source and target were the same slot. */
	InvalidSlot,
	/** There is no room for the items. */
	NotEnoughSpace,
	/** The items would put the inventory over its weight limit. */
	OverWeight,
	/** The inventory, or the source slot, does not hold enough of the item. */
	NotEnoughItems,
	/** A partial stack cannot be moved onto a slot holding a different item. */
	SlotOccupied,
	/** The recipe ID is not a known recipe definition, or the recipe is malformed. */
	UnknownRecipe,
	/** A craft is already running. */
	Busy,
	/** Called somewhere other than the server. */
	NoAuthority,
	/** The recipe needs a crafting station (forge, workbench...) and the player is not at one. */
	MissingStation,
	/** The player's skill is below what the recipe needs. */
	NotSkilled,
	/** The item is not one that can be eaten or applied. */
	NotUsable,
	/** Using it now would do nothing (full health, no ailment), so it is not spent. */
	NoEffect,
	/** Another item of the same kind was used moments ago. */
	OnCooldown,
	/** Dead, downed, stunned, or in the middle of a swing, dodge or block. */
	CannotUseNow,
};

/**
 * Read-only lookup from IDs to definitions. Inventory logic asks this for stack sizes and weights,
 * so it works the same in the player component, the server NPC simulation and tests.
 * Implemented by UDAItemCatalogSubsystem in game; tests provide their own.
 */
class DAGAMEPLAY_API FDAItemCatalog
{
public:
	virtual ~FDAItemCatalog() = default;

	virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const = 0;
	virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const = 0;

	/** The recipe that makes ItemId (the first by recipe ID when several do), or null. Repairs take their materials from it. */
	virtual const UDARecipeDefinition* FindRecipeProducing(FName ItemId) const { return nullptr; }
};
