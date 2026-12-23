// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAQuestTypes.h"
#include "DAUIWidgets.h"
#include "DAUIQuestPanel.generated.h"

class UButton;
class UDAQuestComponent;
class UProgressBar;
class UTextBlock;
class UVerticalBox;
class UWidget;

/**
 * The quest log (L). Left: every quest the player carries, finished work first. Right: the chosen quest's giver,
 * place, what is asked, progress, reward and time left, with Turn in and Abandon (press twice). Reads the owner-only
 * view the server replicates; turning in and abandoning are ID-only requests the server checks.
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
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION() void HandleQuestsChanged();
	UFUNCTION() void HandleQuestResult(int64 QuestId, EDAQuestResult Result);
	UFUNCTION() void HandleRowClicked(UDAUISlotButton* Button);
	UFUNCTION() void HandleTurnIn();
	UFUNCTION() void HandleAbandon();

	void Bind();
	void Unbind();
	void RedrawList();
	void RedrawDetail();
	const FDAQuestView* FindSelected() const;
	UDAQuestComponent* FindQuests() const;

	UPROPERTY(Transient) TObjectPtr<UVerticalBox> ListBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> EmptyText;
	UPROPERTY(Transient) TObjectPtr<UWidget> DetailBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> GiverText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DescriptionText;
	UPROPERTY(Transient) TObjectPtr<UWidget> ProgressRow;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ProgressBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ProgressText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RewardText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TimeText;
	UPROPERTY(Transient) TObjectPtr<UButton> TurnInButton;
	UPROPERTY(Transient) TObjectPtr<UButton> AbandonButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> AbandonLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;
	UPROPERTY(Transient) TArray<TObjectPtr<UDAUISlotButton>> RowButtons;

	TWeakObjectPtr<UDAQuestComponent> BoundQuests;
	TArray<FDAQuestView> Sorted;
	int64 SelectedId = 0;
	/** Abandon needs a second press on the same quest. */
	int64 ArmedAbandonId = 0;
	bool bShown = false;
	bool bDirty = true;
};
