// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Items/DAItemTypes.h"
#include "DARecipeDefinition.generated.h"

class UTexture2D;

/**
 * One recipe: items in, items out, and how long it takes. Players and NPCs craft from the same recipes.
 * The recipe ID is the asset name, the same rule as items (see UDAItemDefinition).
 */
UCLASS(BlueprintType, Const)
class DAGAMEPLAY_API UDARecipeDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Primary asset type registered in DefaultGame.ini. */
	static const FPrimaryAssetType RecipeAssetType;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UFUNCTION(BlueprintPure, Category = "Recipe")
	FName GetRecipeId() const { return GetFName(); }

	/** True when the recipe has at least one input and one output and every count is positive. */
	bool IsWellFormed() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe|Display")
	FText DisplayName;

	/** Unset = the item catalog uses the first output's icon, or a recipe page (see DAItemIcons). Soft, as for items. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe|Display")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Consumed when the craft completes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe")
	TArray<FDAItemAmount> Inputs;

	/** Produced when the craft completes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe")
	TArray<FDAItemAmount> Outputs;

	/** Real-time seconds for a player craft. The NPC simulation scales this by its own time ratio. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float CraftSeconds = 0.f;

	/**
	 * A skill (for example Skill_Smithing) a player needs at RequiredSkillLevel before they can start this craft.
	 * None = anyone can. NPC crafting does not check it: NPCs have no skills yet.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe|Skill")
	FName RequiredSkill;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe|Skill", meta = (ClampMin = "0", UIMax = "100"))
	int32 RequiredSkillLevel = 0;

	/** What the d20 quality roll has to reach (see FDACraftQualityRules). 0 = worked out from the skill level and craft time. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe|Skill", meta = (ClampMin = "0", UIMax = "30"))
	int32 QualityDifficulty = 0;

	/** Free-form classification, e.g. the station or skill the recipe belongs to. Not enforced yet. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe")
	FGameplayTagContainer RecipeTags;
};
