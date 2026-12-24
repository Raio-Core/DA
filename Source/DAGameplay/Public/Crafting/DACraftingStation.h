// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Crafting/DACraftingRuleTypes.h"
#include "Crafting/DACraftQuality.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interaction/DAInteractable.h"
#include "DACraftingStation.generated.h"

class APawn;
class FDAItemCatalog;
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

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Crafting")
	FGameplayTag GetStationTag() const { return StationTag; }

	/** Server/populator setup for runtime-spawned stations. */
	void SetStationTag(const FGameplayTag& InTag) { StationTag = InTag; }

	/** DisplayName, or the station kind's name in Project Settings > DarkAge Crafting, or the last part of the tag. */
	UFUNCTION(BlueprintPure, Category = "Crafting")
	FText GetStationName() const;

	/** Furthest, in cm, a player's body may be for the server to count this station (start and finish of a craft). */
	float GetServerCraftRange() const { return ServerCraftRange; }

	/** Added to the quality roll of everything made here. */
	int32 GetQualityBonus() const { return QualityBonus; }

	// IDAInteractable
	virtual FText GetInteractionPrompt(const APawn* Interactor) const override;
	virtual float GetInteractionRange() const override { return InteractionRange; }
	virtual void OnInteractLocal(APawn* Interactor) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Crafting")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/**
	 * What kind of station this is. Recipes tagged with this tag (or a parent of it) can be made here.
	 * Replicated because stations spawned by the server's world populator get theirs after spawning.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Crafting", meta = (Categories = "Station"))
	FGameplayTag StationTag;

	/** Shown in the prompt and the window title. Empty uses the station kind's name from Project Settings > DarkAge Crafting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	FText DisplayName;

	/** How close, in cm, the prompt appears. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (ClampMin = "50.0", Units = "cm"))
	float InteractionRange = 250.f;

	/** How close, in cm, the server requires the body to stay while crafting. A little above InteractionRange. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (ClampMin = "50.0", Units = "cm"))
	float ServerCraftRange = 450.f;

	/** Added to the d20 quality roll of everything made at this station: a master's forge might give 2, a camp forge -2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (UIMin = "-5", UIMax = "5"))
	int32 QualityBonus = 0;
};

/**
 * Which station and skill a recipe needs, whether a player meets them, and how the quality roll stands. The server
 * decides with these and the crafting screen previews with the same ones. Designers change the answers in
 * Project Settings > DarkAge Crafting.
 */
struct DAGAMEPLAY_API FDACraftingRules
{
	/**
	 * The station kind a recipe needs: its row in Project Settings > DarkAge Crafting if that overrides the station,
	 * otherwise the first Station.* tag in its RecipeTags, otherwise the starter mapping for
	 * the code preset recipes (GetPresetStation). Invalid tag = made by hand anywhere.
	 */
	static FGameplayTag GetRequiredStation(const UDARecipeDefinition& Recipe);

	/**
	 * Starter station for the code preset recipes (DAItemPresets), so the presets need a station without editing
	 * their table: cooking and bandages at a hearth, remedies at an alchemist's table, tanning recipes at a tannery, sawing, fletching, bows, spears, staves
	 * and jerkins at a workbench, smelting and metal gear at a forge. Recipe_SaltMeat and unknown IDs: none.
	 * An asset recipe with a Station tag of its own always wins.
	 */
	static FGameplayTag GetPresetStation(FName RecipeId);

	/** True if a station tagged StationTag can make a recipe needing Required. Required invalid = always. */
	static bool StationServes(const FGameplayTag& StationTag, const FGameplayTag& Required);

	/** True if Recipe can be made at a station tagged StationTag: it serves the recipe, or lists it as an extra. */
	static bool IsMadeAt(const FGameplayTag& StationTag, const UDARecipeDefinition& Recipe);

	/** The nearest station in Body's world that makes Recipe and is within its server craft range, or null. */
	static const ADACraftingStation* FindStationInReach(const AActor& Body, const UDARecipeDefinition& Recipe);

	/** The same for work that is not a recipe (repairs): the nearest station that serves Required. */
	static const ADACraftingStation* FindStationInReach(const AActor& Body, const FGameplayTag& Required);

	/**
	 * Server: true if Body may craft Recipe where it stands: the recipe needs no station, or a serving station is in
	 * reach. A missing body (dead, not spawned) can only make hand recipes.
	 */
	static bool CanCraftHere(const AActor* Body, const UDARecipeDefinition& Recipe);

	// ---- Designer data ----

	/** The entry for StationTag, or for its closest parent that has one. Null if none does. */
	static const FDACraftingStationInfo* FindStationInfo(const FGameplayTag& StationTag);

	/** False if designers switched the recipe off for players. */
	static bool IsEnabled(const UDARecipeDefinition& Recipe);

	/** The skill a player needs to start Recipe, after overrides. No skill when gates are switched off. */
	static FDACraftSkillGate GetSkillGate(const UDARecipeDefinition& Recipe);

	static const FDACraftQualityRules& GetQualityRules();

	// ---- Quality ----

	/** The skill behind Recipe's quality roll: the one it is gated on, otherwise the one it trains. None if neither. */
	static FName GetCraftSkill(const UObject* WorldContext, const UDARecipeDefinition& Recipe);

	/** Whether making Recipe rolls for quality at all. */
	static bool RollsQuality(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe);

	/** What Player (a player state) would roll for Recipe with its Body where it now stands. */
	static FDACraftQualityCheck GetQualityCheck(const AActor* Player, const AActor* Body, const UDARecipeDefinition& Recipe);
	/** A recipe only the prison workshop serves (its own station tag, not a parent's): only prisoners may craft it. */
	static bool IsPrisonRecipe(const UDARecipeDefinition& Recipe);
};
