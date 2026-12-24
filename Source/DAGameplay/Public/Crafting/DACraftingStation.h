// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interaction/DAInteractable.h"
#include "DACraftingStation.generated.h"

class APawn;
class UDARecipeDefinition;
class UStaticMeshComponent;

/**
 * A workbench, forge, tannery or hearth. Place one in the level (or a Blueprint of it with a mesh from the purchased
 * packs) and pick its StationTag. Walking up and pressing E opens the crafting window for that station.
 *
 * The station itself holds no state and runs no crafts: crafting is still UDAInventoryComponent::RequestCraft. The
 * server checks, when the craft starts and again when it finishes, that the player's body is next to a station of the
 * kind the recipe needs (see FDACraftingRules). Walk away mid-craft and the craft fails with nothing spent.
 */
UCLASS(Blueprintable)
class DAGAMEPLAY_API ADACraftingStation : public AActor, public IDAInteractable
{
	GENERATED_BODY()

public:
	ADACraftingStation();

	UFUNCTION(BlueprintPure, Category = "Crafting")
	FGameplayTag GetStationTag() const { return StationTag; }

	/** Server/populator setup for runtime-spawned stations. */
	void SetStationTag(const FGameplayTag& InTag) { StationTag = InTag; }

	/** DisplayName, or the last part of the station tag when that is empty. */
	UFUNCTION(BlueprintPure, Category = "Crafting")
	FText GetStationName() const;

	/** Furthest, in cm, a player's body may be for the server to count this station (start and finish of a craft). */
	float GetServerCraftRange() const { return ServerCraftRange; }

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return InteractionRange; }
	virtual void OnInteractLocal(APawn* Interactor) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Crafting")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** What kind of station this is. Recipes tagged with this tag (or a parent of it) can be made here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (Categories = "Station"))
	FGameplayTag StationTag;

	/** Shown in the prompt and the window title. Empty uses the tag ("Forge"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	FText DisplayName;

	/** How close, in cm, the prompt appears. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (ClampMin = "50.0", Units = "cm"))
	float InteractionRange = 250.f;

	/** How close, in cm, the server requires the body to stay while crafting. A little above InteractionRange. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (ClampMin = "50.0", Units = "cm"))
	float ServerCraftRange = 450.f;
};

/** Which station a recipe needs, and whether a player is at one. Server checks; the window uses them to filter. */
struct DAGAMEPLAY_API FDACraftingRules
{
	/**
	 * The station kind a recipe needs: the first Station.* tag in its RecipeTags, otherwise the starter mapping for
	 * the code preset recipes (GetPresetStation). Invalid tag = made by hand anywhere.
	 */
	static FGameplayTag GetRequiredStation(const UDARecipeDefinition& Recipe);

	/**
	 * Starter station for the code preset recipes (DAItemPresets), so the presets need a station without editing
	 * their table: Recipe_CookMeat and Recipe_BakeBread at a hearth, both tanning recipes at a tannery, sawing, fletching, bows, spears, staves
	 * and jerkins at a workbench, smelting and metal gear at a forge. Recipe_SaltMeat and unknown IDs: none.
	 * An asset recipe with a Station tag of its own always wins.
	 */
	static FGameplayTag GetPresetStation(FName RecipeId);

	/** True if a station tagged StationTag can make a recipe needing Required. Required invalid = always. */
	static bool StationServes(const FGameplayTag& StationTag, const FGameplayTag& Required);

	/** The nearest station in Body's world that serves Required and is within its server craft range, or null. */
	static const ADACraftingStation* FindStationInReach(const AActor& Body, const FGameplayTag& Required);

	/**
	 * Server: true if Body may craft Recipe where it stands: the recipe needs no station, or a serving station is in
	 * reach. A missing body (dead, not spawned) can only make hand recipes.
	 */
	static bool CanCraftHere(const AActor* Body, const UDARecipeDefinition& Recipe);

	/** A recipe only the prison workshop serves (its own station tag, not a parent's): only prisoners may craft it. */
	static bool IsPrisonRecipe(const UDARecipeDefinition& Recipe);
};
