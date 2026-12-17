// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIWidgets.h"
#include "Infamy/DABountyBoard.h"
#include "Infamy/DABountyListing.h"
#include "DAUIBountyPanel.generated.h"

class UButton;
class UDAInfamyComponent;
class UEditableTextBox;
class UTextBlock;
class UVerticalBox;

/**
 * Infamy and the bounty board. Shows your own standing, then every online player who has a bounty on them with the
 * total reward (never your own total, never who funded it). Pick a player, type an amount and press Place to put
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
	UFUNCTION() void HandleAmountChanged(const FText& Text);

	void Bind();
	void Unbind();
	void RedrawStanding();
	void RedrawBoard();
	void RefreshForm();
	UDAInfamyComponent* GetInfamy() const;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> StandingText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> BoardList;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelectedText;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> AmountBox;
	UPROPERTY(Transient) TObjectPtr<UButton> PlaceButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;

	TWeakObjectPtr<UDAInfamyComponent> BoundInfamy;
	TArray<FDABountyListing> Board;
	TWeakObjectPtr<APlayerState> Selected;
	float SecondsSinceRefresh = 1000.f;
	bool bBoardDirty = false;
	bool bFormDirty = true;
	bool bShown = false;
};
