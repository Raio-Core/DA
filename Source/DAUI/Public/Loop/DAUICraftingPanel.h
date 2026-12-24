// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Loop/DAUICraftingLogic.h"
#include "DAUICraftingPanel.generated.h"

class ADACraftingStation;
class UDAUISlotButton;
class UDARecipeDefinition;
class UTextBlock;
class UVerticalBox;

/**
 * The crafting screen inside the loop window: the station's recipes on the left, filtered by skill and materials, and
 * on the right the chosen one with its materials, skill, quality chances and the Craft button.
 *
 * Reads replicated state only. The one thing it sends is UDAInventoryComponent::RequestCraft; the server checks the
 * station, skill, materials and room again and makes the roll. UDAUILoopWindow owns it and says when to redraw.
 * Project Settings > DarkAge UI > Crafting has its layout and list rules, DarkAge Crafting has the recipes and odds.
 */
UCLASS()
class DAUI_API UDAUICraftingPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Points the screen at Station with the default filter. Draws at the next Redraw. */
	void ShowStation(ADACraftingStation* InStation);

	/** Rebuilds the list and the details from what the player carries and knows now. */
	void Redraw();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	static constexpr int32 GroupFilter = 1;
	static constexpr int32 GroupRecipe = 2;

	UFUNCTION()
	void HandleButton(UDAUISlotButton* Button);

	UFUNCTION()
	void HandleCraftClicked(UDAUISlotButton* Button);

	void GatherEntries();
	void DrawFilters();
	void DrawList();
	void DrawDetails();
	void DrawMaterials(const FDAUICraftEntry& Entry);
	void DrawQuality(const UDARecipeDefinition& Recipe);

	const FDAUICraftEntry* FindSelected() const;

	UPROPERTY(Transient) TObjectPtr<UVerticalBox> RecipeList;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> DetailBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(Transient) TObjectPtr<UDAUISlotButton> CraftButton;
	UPROPERTY(Transient) TArray<TObjectPtr<UDAUISlotButton>> FilterButtons;

	TWeakObjectPtr<ADACraftingStation> Station;
	/** What the list shows, in order; recipe buttons carry an index into it. */
	TArray<FDAUICraftEntry> Entries;
	/** Recipes the filter left out, so an empty list can say why. */
	int32 HiddenCount = 0;
	EDAUICraftFilter Filter = EDAUICraftFilter::WithinSkill;
	FName SelectedRecipe;
	/** Set by clicks, so the clicked button isn't destroyed inside its own click. */
	bool bRedrawNextTick = false;
};
