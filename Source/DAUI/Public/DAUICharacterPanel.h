// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIWidgets.h"
#include "Items/DAItemTypes.h"
#include "DAUICharacterPanel.generated.h"

class UTextBlock;
class UUniformGridPanel;
class UVerticalBox;
class UButton;
class UDAInventoryComponent;
class UDAEquipmentComponent;

/**
 * Bags and worn gear, including the three Tether slots (gear that never drops on death).
 *
 * Use: click a bag slot to select it, then click another bag slot to move or merge, or a gear slot to wear it;
 * click a worn item and then a bag slot to take it off. The buttons do the same without a second click.
 * Every action is a Request* call on the inventory or equipment component: the server decides, and a refusal
 * is shown at the bottom. Nothing here creates or moves an item by itself.
 */
UCLASS()
class DAUI_API UDAUICharacterPanel : public UDAUIPanel
{
	GENERATED_BODY()

public:
	virtual FText GetTabTitle() const override;
	virtual void OnPanelShown() override;

protected:
	virtual UWidget* BuildLayout(UWidgetTree& Tree) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	enum EGroup : int32 { BagGroup = 1, GearGroup = 2 };

	UFUNCTION() void HandleSlotButton(UDAUISlotButton* Button);
	UFUNCTION() void HandleInventoryChanged(int32 SlotIndex);
	UFUNCTION() void HandleEquipmentChanged(int32 SlotIndex);
	UFUNCTION() void HandleInventoryRejected(EDAInventoryResult Reason);
	UFUNCTION() void HandleEquipmentRejected(EDAEquipmentResult Reason);
	UFUNCTION() void HandleItemUsed(FName ItemId);
	UFUNCTION() void HandleUseClicked();
	UFUNCTION() void HandleEquipClicked();
	UFUNCTION() void HandleTetherClicked();
	UFUNCTION() void HandleUnequipClicked();
	UFUNCTION() void HandleSplitClicked();
	UFUNCTION() void HandleDiscardClicked();

	void Bind();
	void Unbind();
	void Redraw();
	void Select(int32 Group, int32 Index);
	void ClearSelection();
	void SetFeedback(const FText& Text, bool bBad);
	void RefreshDetails();
	void RefreshButtonStates();

	UDAInventoryComponent* GetInventory() const;
	UDAEquipmentComponent* GetEquipment() const;

	UPROPERTY(Transient) TObjectPtr<UUniformGridPanel> BagGrid;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> GearList;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DetailText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WeightText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;
	UPROPERTY(Transient) TObjectPtr<UButton> UseButton;
	UPROPERTY(Transient) TObjectPtr<UButton> EquipButton;
	UPROPERTY(Transient) TObjectPtr<UButton> TetherButton;
	UPROPERTY(Transient) TObjectPtr<UButton> UnequipButton;
	UPROPERTY(Transient) TObjectPtr<UButton> SplitButton;
	UPROPERTY(Transient) TObjectPtr<UButton> DiscardButton;

	UPROPERTY(Transient) TArray<TObjectPtr<UDAUISlotButton>> BagButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> BagLabels;
	UPROPERTY(Transient) TArray<TObjectPtr<UDAUISlotButton>> GearButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> GearLabels;

	/** Weak: components live on the player state, which can be replaced on travel. */
	TWeakObjectPtr<UDAInventoryComponent> BoundInventory;
	TWeakObjectPtr<UDAEquipmentComponent> BoundEquipment;

	int32 SelectedGroup = 0;
	int32 SelectedIndex = INDEX_NONE;
	bool bDirty = true;
	/** First click on Discard arms it, the second destroys the stack. */
	bool bDiscardArmed = false;
};
