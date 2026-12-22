// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAQuestTypes.h"
#include "DAUIWidgets.h"
#include "DAUIQuestPanel.generated.h"

class UButton;
class UDAQuestComponent;
class UTextBlock;
class UVerticalBox;

/**
 * Quest Log screen inside UDAUIRoot. Lists active & ready-to-turn-in quests sorted by DAUIQuestLogic::SortLog,
 * showing progress bars, time remaining, and server-validated Turn In / Abandon actions.
 */
UCLASS()
class DAUI_API UDAUIQuestPanel : public UDAUIPanel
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

private:
	UFUNCTION() void HandleQuestsChanged();
	UFUNCTION() void HandleQuestResult(int64 QuestId, EDAQuestResult Result);
	UFUNCTION() void HandleRowClicked(UDAUISlotButton* Button);
	UFUNCTION() void HandleTurnInClicked();
	UFUNCTION() void HandleAbandonClicked();

	void Bind();
	void Unbind();
	void RedrawList();
	void RefreshSelection();
	UDAQuestComponent* GetQuestComponent() const;

	UPROPERTY(Transient) TObjectPtr<UVerticalBox> QuestList;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelectedTitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelectedDetailText;
	UPROPERTY(Transient) TObjectPtr<UButton> TurnInButton;
	UPROPERTY(Transient) TObjectPtr<UButton> AbandonButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;

	TArray<FDAQuestView> CachedQuests;
	int64 SelectedQuestId = 0;
	bool bBound = false;
};
