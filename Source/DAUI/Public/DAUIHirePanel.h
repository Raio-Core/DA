// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIWidgets.h"
#include "Hire/DAHireRules.h"
#include "DAUIHirePanel.generated.h"

class UDAHireComponent;
class UTextBlock;
class UVerticalBox;

/**
 * Hirelings (H): everyone working for the player, what they do, their wage, how long they have left and what labour has
 * piled up. Collect takes the goods; Dismiss (press twice) lets them go early with no refund. Hiring itself happens
 * in conversation, where the NPC names their price.
 */
UCLASS()
class DAUI_API UDAUIHirePanel : public UDAUIPanel
{
	GENERATED_BODY()

public:
	virtual FText GetTabTitle() const override;
	virtual void OnPanelShown() override;
	virtual void OnPanelHidden() override;

protected:
	virtual UWidget* BuildLayout(UWidgetTree& Tree) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	enum EGroup : int32 { GroupCollect = 1, GroupDismiss = 2 };

	UFUNCTION() void HandleChanged();
	UFUNCTION() void HandleResult(int64 ContractId, EDAHireResult Result);
	UFUNCTION() void HandleButton(UDAUISlotButton* Button);

	void Bind();
	void Unbind();
	void Redraw();
	UDAHireComponent* FindHire() const;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> SummaryText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> ListBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;

	TWeakObjectPtr<UDAHireComponent> BoundHire;
	TArray<FDAHireView> Shown;
	int64 ArmedDismissId = 0;
	bool bShown = false;
	bool bDirty = true;
};
