// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUILoopWindow.generated.h"

class ADACraftingStation;
class ADALootContainer;
class UButton;
class UCanvasPanelSlot;
class UDAUICraftingPanel;
class UDAUISlotButton;
class UScrollBox;
class USizeBox;
class UTextBlock;
class UVerticalBox;

/** What the loop window is showing. */
enum class EDAUILoopMode : uint8
{
	None,
	Crafting,
	Merchant,
	Loot,
};

/**
 * The window the first playable loop opens from the world: a crafting station's screen (UDAUICraftingPanel), a
 * merchant's lines, or a dead player's remains. Built in C++ like the other screens; reads replicated state only and sends nothing but
 * the components' Request* calls (craft, repair, buy, sell, take), so the server decides everything.
 * Opened and closed by UDAUILoopSubsystem.
 */
UCLASS()
class DAUI_API UDAUILoopWindow : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowFor(EDAUILoopMode InMode, AActor* InTarget);
	void Hide();

	EDAUILoopMode GetMode() const { return Mode; }
	AActor* GetTarget() const { return Target.Get(); }

	/** A line under the list for answers from the server ("Your bags are full"). */
	void SetFeedback(const FText& Text, bool bBad);

	/** Ask for a redraw on the next tick (the bag, the coin or the target changed). */
	void MarkDirty() { bDirty = true; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION()
	void HandleRowButton(UDAUISlotButton* Button);

	UFUNCTION()
	void HandleCloseClicked();

	/** A cheap fingerprint of everything the current mode draws, so the list is rebuilt only when it changes. */
	FString BuildSignature() const;

	void Redraw();
	void DrawCrafting();
	/** Worn-down gear the player has on, when this station does repairs. Row index = equipment slot. */
	void DrawRepairs();
	/** Large and centred with the crafting screen, or small and to the right with the row list. */
	void ApplyLayout();
	void DrawMerchant();
	void DrawLoot();

	/** Adds one row: IconItem's icon if it has one, a label that fills the width and up to four buttons (Group = action, Index = row). */
	void AddRow(const FText& Label, const TArray<TPair<int32, FText>>& Buttons, const TArray<bool>& Enabled, int32 RowIndex, bool bDim = false, FName IconItem = NAME_None);

	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> RowScroll;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> RowList;
	UPROPERTY(Transient) TObjectPtr<UDAUICraftingPanel> CraftingPanel;
	UPROPERTY(Transient) TObjectPtr<USizeBox> WindowSize;
	UPROPERTY(Transient) TObjectPtr<UCanvasPanelSlot> WindowSlot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;
	UPROPERTY(Transient) TObjectPtr<UButton> CloseButton;

	/** The count each merchant button would send, by row index and action. */
	TMap<int32, int32> RowCounts;

	/** One marked copy offered for buying or selling, at the price drawn beside it. */
	struct FCopyOffer
	{
		int32 LineIndex = INDEX_NONE;
		FGuid Copy;
		int64 Price = 0;
	};

	/** What the buttons on the marked copies' rows stand for, by button index. */
	TArray<FCopyOffer> CopyOffers;

	EDAUILoopMode Mode = EDAUILoopMode::None;
	TWeakObjectPtr<AActor> Target;
	FString LastSignature;
	bool bDirty = true;
	float SecondsSinceCheck = 0.f;
};
