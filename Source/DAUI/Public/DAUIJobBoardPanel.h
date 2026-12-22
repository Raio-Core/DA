// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAQuestTypes.h"
#include "DAUIWidgets.h"
#include "DAUIJobBoardPanel.generated.h"

class UButton;
class UDAQuestComponent;
class UTextBlock;
class UVerticalBox;

/**
 * The settlement's job board: supply orders from working folk who ran out of something, hungry people asking for food,
 * and calls to clear the roads. Opens on its own when the player reads a board (ADAJobBoard), showing the last board
 * the server sent. Accept is an ID-only request; the reward is set aside from the asker's own purse when you accept.
 */
UCLASS()
class DAUI_API UDAUIJobBoardPanel : public UDAUIPanel
{
	GENERATED_BODY()

public:
	virtual FText GetTabTitle() const override;
	virtual void OnPanelShown() override;
	virtual void OnPanelHidden() override;

	/** A board answer from the server. UDAUISubsystem forwards it (and opens this tab), since a hidden panel does not tick. */
	void ReceiveBoard(FName Region, const TArray<FDAQuestView>& Offers);

protected:
	virtual UWidget* BuildLayout(UWidgetTree& Tree) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION() void HandleQuestResult(int64 QuestId, EDAQuestResult Result);
	UFUNCTION() void HandleAcceptClicked(UDAUISlotButton* Button);
	UFUNCTION() void HandleRefresh();

	void Bind();
	void Unbind();
	void Redraw();
	UDAQuestComponent* FindQuests() const;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> ListBox;
	UPROPERTY(Transient) TObjectPtr<UButton> RefreshButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;

	TWeakObjectPtr<UDAQuestComponent> BoundQuests;
	FName BoardRegion;
	TArray<FDAQuestView> Offers;
	bool bHaveBoard = false;
	TSet<int64> Pending;
	TSet<int64> Taken;
	bool bShown = false;
	bool bDirty = true;
};
