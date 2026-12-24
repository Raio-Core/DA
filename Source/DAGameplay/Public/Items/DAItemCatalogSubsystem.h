// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Items/DAItemTypes.h"
#include "DAItemCatalogSubsystem.generated.h"

class UDAItemDefinition;
class UDARecipeDefinition;

/**
 * Loads every DAItem and DARecipe primary asset when the game instance starts and answers ID lookups.
 * One catalog per game instance, shared by player inventories and the server NPC simulation.
 *
 * Definitions are small (icons are soft references), so loading them all up front is cheap and keeps
 * lookups synchronous on the server.
 */
UCLASS()
class DAGAMEPLAY_API UDAItemCatalogSubsystem : public UGameInstanceSubsystem, public FDAItemCatalog
{
	GENERATED_BODY()

public:
	/** Returns the catalog for WorldContextObject's game instance, or null if there is none yet. */
	static const UDAItemCatalogSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FDAItemCatalog
	virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override;
	virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override;
	virtual const UDARecipeDefinition* FindRecipeProducing(FName ItemId) const override;

	UFUNCTION(BlueprintPure, Category = "DA|Items", meta = (DisplayName = "Find Item Definition"))
	const UDAItemDefinition* BP_FindItemDefinition(FName ItemId) const { return FindItemDefinition(ItemId); }

	UFUNCTION(BlueprintPure, Category = "DA|Items", meta = (DisplayName = "Find Recipe Definition"))
	const UDARecipeDefinition* BP_FindRecipeDefinition(FName RecipeId) const { return FindRecipeDefinition(RecipeId); }

	int32 NumItems() const { return Items.Num(); }
	int32 NumRecipes() const { return Recipes.Num(); }

	/** Every recipe ID in the catalog, sorted, for screens that list recipes (the crafting window). */
	TArray<FName> GetRecipeIds() const;

	/** Every item ID in the catalog, sorted, for admin and debug listings. */
	TArray<FName> GetItemIds() const
	{
		TArray<FName> Ids;
		Items.GetKeys(Ids);
		Ids.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
		return Ids;
	}

private:
	void LoadAllDefinitions();

	/** Adds DAItemPresets, then world-content items (Items.json, ItemsExploration.json), for every ID no asset claimed. */
	void AddCodePresets();

	/** Fills in missing icons from ItemIcons.json. Skipped on dedicated servers, which never draw them. */
	void ApplyIcons();

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UDAItemDefinition>> Items;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UDARecipeDefinition>> Recipes;
};
