// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIWidgets.h"
#include "Items/DAInventory.h"
#include "Stalls/DAStallMarket.h"
#include "Stalls/DAStallTypes.h"
#include "Types/SlateEnums.h"
#include "DAUIStallPanel.generated.h"

class UComboBoxString;
class UDAStallComponent;
class UEditableTextBox;
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;

/**
 * The market stall screen. Left: goods for sale, narrowed by town, kind, crafting skill and order. Middle: buy what is
 * picked on the left, or put up something from the bags, with the fee and tax shown first. Right: the player's own
 * listings and what waits to be collected here.
 *
 * Opens when the player uses a stall. It only asks through UDAStallComponent; the server decides.
 */
UCLASS()
class DAUI_API UDAUIStallPanel : public UDAUIPanel
{
	GENERATED_BODY()

public:
	virtual FText GetTabTitle() const override;
	virtual void OnPanelShown() override;
	virtual void OnPanelHidden() override;

	/** Starts from everything for sale in Town the next time the panel is shown. */
	void LookIn(FName Town);

protected:
	virtual UWidget* BuildLayout(UWidgetTree& Tree) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	enum EGroup : int32 { GroupListing = 1, GroupPage, GroupBag, GroupAction, GroupTakeDown };
	enum EAction : int32 { ActionTrade = 0, ActionCollect, ActionRefresh };

	UFUNCTION() void HandleData();
	UFUNCTION() void HandleReceipt(const FDAStallReceipt& Receipt);
	UFUNCTION() void HandleButton(UDAUISlotButton* Button);
	UFUNCTION() void HandleFilterChanged(FString Choice, ESelectInfo::Type How);
	UFUNCTION() void HandleTextChanged(const FText& Text);
	UFUNCTION() void HandleBagChanged(int32 SlotIndex);
	UFUNCTION() void HandleCoinsChanged(int64 NewCoins);

	void Bind();
	void Unbind();
	void Search();
	void Trade();
	void EnsureGoods();
	void RedrawFilters();
	void RedrawListings();
	void RedrawBags();
	void RedrawForm();
	void RedrawOwn();

	const FDAStallRow* FindPicked() const;
	/** How many the player carries of what is picked in the bags. */
	int32 CountPicked() const;
	int64 GetPurseCoins() const;
	FText NameOf(FName ItemId) const;
	/** NameOf, with the durability left when it is gear. Mark's quality changes the full durability. */
	FText NameOf(FName ItemId, int32 Wear, const FDAItemProvenance& Mark = FDAItemProvenance()) const;
	/** What is picked in the bags is more worn than stalls here take. */
	bool IsPickedTooWorn() const;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderText;
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> TownFilter;
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> CategoryFilter;
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> SkillFilter;
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> SortFilter;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> ListingsBox;
	UPROPERTY(Transient) TObjectPtr<UDAUISlotButton> PrevButton;
	UPROPERTY(Transient) TObjectPtr<UDAUISlotButton> NextButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PageLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PickedText;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> PriceBox;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> QuantityBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> QuoteText;
	UPROPERTY(Transient) TObjectPtr<UDAUISlotButton> TradeButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TradeLabel;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> BagsBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OwnHeader;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> OwnBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WaitingText;
	UPROPERTY(Transient) TObjectPtr<UDAUISlotButton> CollectButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;

	TWeakObjectPtr<UDAStallComponent> BoundStalls;
	FDAStallQuery Query;
	/** Known crafted items, so the bags list only offers what a stall takes. */
	FDAStallGoods Goods;
	bool bGoodsBuilt = false;

	/** What each choice in a filter stands for, by index. */
	TArray<FName> TownChoices;
	TArray<FName> SkillChoices;
	TArray<FDAInventorySlot> ShownBags;

	/** One of these at most: a listing to buy from, or an item in the bags to sell. */
	int64 PickedListing = 0;
	FName PickedItem;
	/** Which of them: those that have lost exactly this much durability. */
	int32 PickedWear = 0;
	/** The picked crafted copy, with its maker's mark. Unset when plain goods are picked. */
	FDAItemProvenance PickedMark;

	bool bShown = false;
	/** True while the filters are filled in by code, so that does not count as the player choosing. */
	bool bFillingFilters = false;
	bool bDataDirty = true;
	bool bBagsDirty = true;
	bool bFormDirty = true;
};
