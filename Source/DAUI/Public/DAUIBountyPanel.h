// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIWidgets.h"
#include "Infamy/DABountyBoard.h"
#include "Infamy/DABountyListing.h"
#include "Renown/DARenownComponent.h"
#include "DAUIBountyPanel.generated.h"

class UButton;
class UDAInfamyComponent;
class UEditableTextBox;
class UTextBlock;
class UVerticalBox;
class UWrapBox;

/**
 * Renown, infamy and the bounty board. Shows your own standing, what each power thinks of you, your title and morality,
 * and the fine the local power would take to forgive you (the server checks the price again and takes the coin). Then every online player who has a bounty on them with the
 * total reward (yours included; never who funded it). Pick a player, type an amount and press Place to put
 * your own coin on their head: the server checks the minimum, your bounty cap and your funds, and takes the coin.
 * Bounties are collected by killing the target, so there is nothing to accept here.
 */
UCLASS()
class DAUI_API UDAUIBountyPanel : public UDAUIPanel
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
	UFUNCTION() void HandleBoard(const TArray<FDABountyListing>& Listings);
	UFUNCTION() void HandlePostResult(EDAPostBountyResult Result);
	UFUNCTION() void HandleRowClicked(UDAUISlotButton* Button);
	UFUNCTION() void HandlePlaceClicked();
	UFUNCTION() void HandleAmnestyClicked();
	UFUNCTION() void HandleAmountChanged(const FText& Text);

	void Bind();
	void Unbind();
	void RedrawStanding();
	/** Redraws what powers think of the player when the server sent something new. */
	void RedrawRenown();
	void RedrawBoard();
	void RefreshForm();
	UDAInfamyComponent* GetInfamy() const;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> StandingText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MoralityText;
	UPROPERTY(Transient) TObjectPtr<UWrapBox> RenownList;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> AmnestyText;
	UPROPERTY(Transient) TObjectPtr<UButton> AmnestyButton;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> BoardList;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelectedText;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> AmountBox;
	UPROPERTY(Transient) TObjectPtr<UButton> PlaceButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;

	TWeakObjectPtr<UDAInfamyComponent> BoundInfamy;
	TArray<FDABountyListing> Board;
	/** The renown on screen, to redraw only on a change. */
	FDARenownOwnView ShownRenown;
	FText ShownTitle;
	bool bRenownDrawn = false;
	TWeakObjectPtr<APlayerState> Selected;
	float SecondsSinceRefresh = 1000.f;
	bool bBoardDirty = false;
	bool bFormDirty = true;
	bool bShown = false;
};
