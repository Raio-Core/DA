// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIMarketLogic.h"
#include "DAUIWidgets.h"
#include "Market/DAMarketTypes.h"
#include "DAUIMarketPanel.generated.h"

class UEditableTextBox;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UDAMarketComponent;

/**
 * The regional market screen: browse what is for sale in the region the player stands in, place and cancel
 * orders, and collect proceeds. It only calls UDAMarketComponent's Request* functions; the server checks the
 * region, the rate limit, the wallet and the inventory, and moves every item and coin itself.
 */
UCLASS()
class DAUI_API UDAUIMarketPanel : public UDAUIPanel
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
	/** Which grid a UDAUISlotButton belongs to. */
	static constexpr int32 GroupListing = 1;
	static constexpr int32 GroupBag = 2;
	static constexpr int32 GroupOrder = 3;
	static constexpr int32 GroupSide = 4;
	static constexpr int32 GroupPage = 5;
	static constexpr int32 GroupAction = 6;

	static constexpr int32 ActionPlace = 0;
	static constexpr int32 ActionCollect = 1;
	static constexpr int32 ActionRefresh = 2;

	UFUNCTION()
	void HandleButton(UDAUISlotButton* Button);

	UFUNCTION()
	void HandleTextChanged(const FText& Text);

	// ---- Market events (owning client) ----
	UFUNCTION()
	void HandleRegionChanged(FName RegionId);
	UFUNCTION()
	void HandleRejected(EDAMarketResult Reason);
	UFUNCTION()
	void HandleOrderPlaced(const FDAMarketPlaceResult& Result);
	UFUNCTION()
	void HandleItemSummary(const FDAMarketItemSummary& Summary);
	UFUNCTION()
	void HandleListings(FName RegionId, int32 Offset, const TArray<FDAMarketListing>& Listings);
	UFUNCTION()
	void HandleMyOrders(FName RegionId, const TArray<FDAMarketOrder>& Orders, const FDAMarketClaims& Claims);
	UFUNCTION()
	void HandleTrade(const FDAMarketFill& Fill);
	UFUNCTION()
	void HandleCollected(const FDAMarketCollectResult& Result);

	// ---- Other state we mirror ----
	UFUNCTION()
	void HandleInventorySlotChanged(int32 SlotIndex);
	UFUNCTION()
	void HandleCoinsChanged(int64 NewCoins);

	void BindEvents();
	void UnbindEvents();

	UDAMarketComponent* GetMarket() const;
	FText ItemName(FName ItemId) const;
	int32 HeldCount(FName ItemId) const;

	void RequestAll();
	void RequestListingsPage(int32 NewOffset);
	void SelectItem(FName ItemId, int64 SuggestedPrice);
	void SetFeedback(const FText& Text, bool bBad);

	void RebuildListings();
	void RebuildSummary();
	void RebuildBags();
	void RebuildOrders();
	void RefreshForm();

	// ---- Layout pieces ----
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RegionText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> ListingsBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PageText;
	UPROPERTY(Transient) TObjectPtr<UDAUISlotButton> PrevButton;
	UPROPERTY(Transient) TObjectPtr<UDAUISlotButton> NextButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelectedText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> SummaryBox;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> BagsBox;
	UPROPERTY(Transient) TObjectPtr<UDAUISlotButton> BuyButton;
	UPROPERTY(Transient) TObjectPtr<UDAUISlotButton> SellButton;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> PriceBox;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> QuantityBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PreviewText;
	UPROPERTY(Transient) TObjectPtr<UDAUISlotButton> PlaceButton;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> OrdersBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ClaimsText;
	UPROPERTY(Transient) TObjectPtr<UDAUISlotButton> CollectButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;

	// ---- Mirrored server data ----
	FName Region;
	int32 ListingsOffset = 0;
	int32 PageSizeSeen = 0;
	TArray<FDAMarketListing> Listings;
	FName SelectedItem;
	FDAMarketItemSummary Summary;
	bool bHasSummary = false;
	TArray<FDAMarketOrder> Orders;
	FDAMarketClaims Claims;
	EDAMarketSide Side = EDAMarketSide::Buy;

	bool bListingsDirty = false;
	bool bSummaryDirty = false;
	bool bBagsDirty = false;
	bool bOrdersDirty = false;
	bool bFormDirty = false;
	bool bEventsBound = false;
};
