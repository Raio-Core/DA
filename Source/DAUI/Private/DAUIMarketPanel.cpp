// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIMarketPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAPlayerState.h"
#include "DAUIFormat.h"
#include "DAUISettings.h"
#include "Economy/DAWalletComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAInventoryComponent.h"
#include "Market/DAMarketComponent.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "DAUIMarketPanel"

namespace DAUIMarketPanelPrivate
{
	FPrimaryAssetId ItemAssetId(FName ItemId)
	{
		return FPrimaryAssetId(FPrimaryAssetType(TEXT("DAItem")), ItemId);
	}

	/** A bordered column with a heading, returned so the caller can add content to it. */
	UVerticalBox* MakeColumn(UWidgetTree& Tree, UHorizontalBox* Row, const FText& Heading, float FillWeight)
	{
		UBorder* Border = Tree.ConstructWidget<UBorder>();
		Border->SetBrushColor(FLinearColor(0.06f, 0.06f, 0.08f, 0.9f));
		Border->SetPadding(FMargin(8.f));
		UHorizontalBoxSlot* Slot = Row->AddChildToHorizontalBox(Border);
		Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Slot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		Slot->SetHorizontalAlignment(HAlign_Fill);
		(void)FillWeight;

		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
		Border->AddChild(Column);
		Column->AddChildToVerticalBox(DAUIBuild::Text(Tree, Heading, 16, DAUIBuild::AccentColor()))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		return Column;
	}

	UDAUISlotButton* AddLabelButton(UWidgetTree& Tree, UVerticalBox* Parent, int32 Group, int32 Index, const FText& Label, float Width, float Height)
	{
		UTextBlock* LabelBlock = nullptr;
		UDAUISlotButton* Button = DAUIBuild::SlotButton(Tree, Group, Index, LabelBlock, Width, Height);
		LabelBlock->SetText(Label);
		if (Parent)
		{
			Parent->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
		}
		return Button;
	}

	/** A row button that starts with the item's icon (none = name only, as without the icon pack). */
	UDAUISlotButton* MakeItemRow(UWidgetTree& Tree, const UObject* WorldContext, FName ItemId, int32 Group, int32 Index, UTextBlock*& OutLabel, float Width, float Height)
	{
		const float IconSize = GetDefault<UDAUISettings>()->TradeRowIconSize;
		UImage* Icon = nullptr;
		UDAUISlotButton* Button = DAUIBuild::ItemSlotButton(Tree, Group, Index, Icon, OutLabel, Width, Height, IconSize);
		DAUIBuild::SetItemIcon(Icon, WorldContext, ItemId, IconSize);
		return Button;
	}
}

FText UDAUIMarketPanel::GetTabTitle() const
{
	return LOCTEXT("Tab", "Market (B)");
}

UDAMarketComponent* UDAUIMarketPanel::GetMarket() const
{
	const ADAPlayerState* PlayerState = GetDAPlayerState();
	return PlayerState ? PlayerState->GetMarketComponent() : nullptr;
}

FText UDAUIMarketPanel::ItemName(FName ItemId) const
{
	if (const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this))
	{
		if (const UDAItemDefinition* Def = Catalog->FindItemDefinition(ItemId))
		{
			if (!Def->DisplayName.IsEmpty())
			{
				return Def->DisplayName;
			}
		}
	}
	return FText::FromName(ItemId);
}

int32 UDAUIMarketPanel::HeldCount(FName ItemId) const
{
	const ADAPlayerState* PlayerState = GetDAPlayerState();
	const UDAInventoryComponent* Inventory = PlayerState ? PlayerState->GetInventoryComponent() : nullptr;
	return Inventory ? Inventory->CountUnwornItem(ItemId) : 0;
}

UWidget* UDAUIMarketPanel::BuildLayout(UWidgetTree& Tree)
{
	using namespace DAUIMarketPanelPrivate;

	UVerticalBox* Root = Tree.ConstructWidget<UVerticalBox>();

	RegionText = DAUIBuild::Text(Tree, FText::GetEmpty(), 15);
	Root->AddChildToVerticalBox(RegionText)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
	Root->AddChildToVerticalBox(Row)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// ---- Left: what is for sale ----
	{
		UVerticalBox* Column = MakeColumn(Tree, Row, LOCTEXT("ForSale", "For sale here"), 1.f);

		UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
		ListingsBox = Tree.ConstructWidget<UVerticalBox>();
		Scroll->AddChild(ListingsBox);
		Column->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		UHorizontalBox* Pager = Tree.ConstructWidget<UHorizontalBox>();
		UTextBlock* PrevLabel = nullptr;
		PrevButton = DAUIBuild::SlotButton(Tree, GroupPage, 0, PrevLabel, 60.f, 26.f);
		PrevLabel->SetText(LOCTEXT("Prev", "Prev"));
		UTextBlock* NextLabel = nullptr;
		NextButton = DAUIBuild::SlotButton(Tree, GroupPage, 1, NextLabel, 60.f, 26.f);
		NextLabel->SetText(LOCTEXT("Next", "Next"));
		PageText = DAUIBuild::Text(Tree, FText::GetEmpty(), 12, DAUIBuild::DimTextColor());
		Pager->AddChildToHorizontalBox(PrevButton)->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
		Pager->AddChildToHorizontalBox(NextButton)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		Pager->AddChildToHorizontalBox(PageText)->SetVerticalAlignment(VAlign_Center);
		Column->AddChildToVerticalBox(Pager)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

		PrevButton->OnSlotClicked.AddDynamic(this, &UDAUIMarketPanel::HandleButton);
		NextButton->OnSlotClicked.AddDynamic(this, &UDAUIMarketPanel::HandleButton);
	}

	// ---- Middle: the order form ----
	{
		UVerticalBox* Column = MakeColumn(Tree, Row, LOCTEXT("Order", "Place an order"), 1.f);

		SelectedText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
		Column->AddChildToVerticalBox(SelectedText)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

		SummaryBox = Tree.ConstructWidget<UVerticalBox>();
		Column->AddChildToVerticalBox(SummaryBox)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

		UHorizontalBox* Sides = Tree.ConstructWidget<UHorizontalBox>();
		UTextBlock* BuyLabel = nullptr;
		BuyButton = DAUIBuild::SlotButton(Tree, GroupSide, 0, BuyLabel, 70.f, 26.f);
		BuyLabel->SetText(LOCTEXT("Buy", "Buy"));
		UTextBlock* SellLabel = nullptr;
		SellButton = DAUIBuild::SlotButton(Tree, GroupSide, 1, SellLabel, 70.f, 26.f);
		SellLabel->SetText(LOCTEXT("Sell", "Sell"));
		BuyButton->OnSlotClicked.AddDynamic(this, &UDAUIMarketPanel::HandleButton);
		SellButton->OnSlotClicked.AddDynamic(this, &UDAUIMarketPanel::HandleButton);
		Sides->AddChildToHorizontalBox(BuyButton)->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
		Sides->AddChildToHorizontalBox(SellButton);
		Column->AddChildToVerticalBox(Sides)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

		Column->AddChildToVerticalBox(DAUIBuild::Text(Tree, LOCTEXT("PriceLabel", "Price each (250, or 1l 5s 2d)"), 12, DAUIBuild::DimTextColor()));
		PriceBox = Tree.ConstructWidget<UEditableTextBox>();
		PriceBox->OnTextChanged.AddDynamic(this, &UDAUIMarketPanel::HandleTextChanged);
		Column->AddChildToVerticalBox(PriceBox)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

		Column->AddChildToVerticalBox(DAUIBuild::Text(Tree, LOCTEXT("QtyLabel", "Quantity"), 12, DAUIBuild::DimTextColor()));
		QuantityBox = Tree.ConstructWidget<UEditableTextBox>();
		QuantityBox->SetText(FText::FromString(TEXT("1")));
		QuantityBox->OnTextChanged.AddDynamic(this, &UDAUIMarketPanel::HandleTextChanged);
		Column->AddChildToVerticalBox(QuantityBox)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

		PreviewText = DAUIBuild::Text(Tree, FText::GetEmpty(), 12);
		PreviewText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(PreviewText)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

		PlaceButton = AddLabelButton(Tree, Column, GroupAction, ActionPlace, LOCTEXT("Place", "Place order"), 120.f, 30.f);
		PlaceButton->OnSlotClicked.AddDynamic(this, &UDAUIMarketPanel::HandleButton);

		Column->AddChildToVerticalBox(DAUIBuild::Text(Tree, LOCTEXT("Bags", "Sell from your bags"), 13, DAUIBuild::AccentColor()))->SetPadding(FMargin(0.f, 8.f, 0.f, 4.f));
		UScrollBox* BagScroll = Tree.ConstructWidget<UScrollBox>();
		BagsBox = Tree.ConstructWidget<UVerticalBox>();
		BagScroll->AddChild(BagsBox);
		Column->AddChildToVerticalBox(BagScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// ---- Right: my orders and what is waiting ----
	{
		UVerticalBox* Column = MakeColumn(Tree, Row, LOCTEXT("MyOrders", "Your orders"), 1.f);

		UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
		OrdersBox = Tree.ConstructWidget<UVerticalBox>();
		Scroll->AddChild(OrdersBox);
		Column->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		ClaimsText = DAUIBuild::Text(Tree, FText::GetEmpty(), 12, DAUIBuild::AccentColor());
		ClaimsText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(ClaimsText)->SetPadding(FMargin(0.f, 6.f, 0.f, 4.f));

		CollectButton = AddLabelButton(Tree, Column, GroupAction, ActionCollect, LOCTEXT("Collect", "Collect"), 120.f, 28.f);
		CollectButton->OnSlotClicked.AddDynamic(this, &UDAUIMarketPanel::HandleButton);

		UDAUISlotButton* Refresh = AddLabelButton(Tree, Column, GroupAction, ActionRefresh, LOCTEXT("Refresh", "Refresh"), 120.f, 28.f);
		Refresh->OnSlotClicked.AddDynamic(this, &UDAUIMarketPanel::HandleButton);
	}

	FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 13);
	FeedbackText->SetAutoWrapText(true);
	Root->AddChildToVerticalBox(FeedbackText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	return Root;
}

void UDAUIMarketPanel::NativeConstruct()
{
	Super::NativeConstruct();
	BindEvents();

	if (const UDAMarketComponent* Market = GetMarket())
	{
		Region = Market->GetCurrentRegion();
	}
	bListingsDirty = bSummaryDirty = bBagsDirty = bOrdersDirty = bFormDirty = true;
	SetFeedback(FText::GetEmpty(), false);
}

void UDAUIMarketPanel::NativeDestruct()
{
	UnbindEvents();
	Super::NativeDestruct();
}

void UDAUIMarketPanel::BindEvents()
{
	if (bEventsBound)
	{
		return;
	}
	ADAPlayerState* PlayerState = GetDAPlayerState();
	if (!PlayerState)
	{
		return;
	}
	if (UDAMarketComponent* Market = PlayerState->GetMarketComponent())
	{
		Market->OnRegionChanged.AddDynamic(this, &UDAUIMarketPanel::HandleRegionChanged);
		Market->OnRequestRejected.AddDynamic(this, &UDAUIMarketPanel::HandleRejected);
		Market->OnOrderPlaced.AddDynamic(this, &UDAUIMarketPanel::HandleOrderPlaced);
		Market->OnItemSummary.AddDynamic(this, &UDAUIMarketPanel::HandleItemSummary);
		Market->OnListings.AddDynamic(this, &UDAUIMarketPanel::HandleListings);
		Market->OnMyOrders.AddDynamic(this, &UDAUIMarketPanel::HandleMyOrders);
		Market->OnTrade.AddDynamic(this, &UDAUIMarketPanel::HandleTrade);
		Market->OnCollected.AddDynamic(this, &UDAUIMarketPanel::HandleCollected);
	}
	if (UDAInventoryComponent* Inventory = PlayerState->GetInventoryComponent())
	{
		Inventory->OnSlotChanged.AddDynamic(this, &UDAUIMarketPanel::HandleInventorySlotChanged);
	}
	if (UDAWalletComponent* Wallet = PlayerState->GetWalletComponent())
	{
		Wallet->OnCoinsChanged.AddDynamic(this, &UDAUIMarketPanel::HandleCoinsChanged);
	}
	bEventsBound = true;
}

void UDAUIMarketPanel::UnbindEvents()
{
	if (!bEventsBound)
	{
		return;
	}
	if (ADAPlayerState* PlayerState = GetDAPlayerState())
	{
		if (UDAMarketComponent* Market = PlayerState->GetMarketComponent())
		{
			Market->OnRegionChanged.RemoveDynamic(this, &UDAUIMarketPanel::HandleRegionChanged);
			Market->OnRequestRejected.RemoveDynamic(this, &UDAUIMarketPanel::HandleRejected);
			Market->OnOrderPlaced.RemoveDynamic(this, &UDAUIMarketPanel::HandleOrderPlaced);
			Market->OnItemSummary.RemoveDynamic(this, &UDAUIMarketPanel::HandleItemSummary);
			Market->OnListings.RemoveDynamic(this, &UDAUIMarketPanel::HandleListings);
			Market->OnMyOrders.RemoveDynamic(this, &UDAUIMarketPanel::HandleMyOrders);
			Market->OnTrade.RemoveDynamic(this, &UDAUIMarketPanel::HandleTrade);
			Market->OnCollected.RemoveDynamic(this, &UDAUIMarketPanel::HandleCollected);
		}
		if (UDAInventoryComponent* Inventory = PlayerState->GetInventoryComponent())
		{
			Inventory->OnSlotChanged.RemoveDynamic(this, &UDAUIMarketPanel::HandleInventorySlotChanged);
		}
		if (UDAWalletComponent* Wallet = PlayerState->GetWalletComponent())
		{
			Wallet->OnCoinsChanged.RemoveDynamic(this, &UDAUIMarketPanel::HandleCoinsChanged);
		}
	}
	bEventsBound = false;
}

void UDAUIMarketPanel::OnPanelShown()
{
	BindEvents();
	if (const UDAMarketComponent* Market = GetMarket())
	{
		Region = Market->GetCurrentRegion();
	}
	bBagsDirty = bFormDirty = true;
	RequestAll();
}

void UDAUIMarketPanel::OnPanelHidden()
{
}

void UDAUIMarketPanel::RequestAll()
{
	UDAMarketComponent* Market = GetMarket();
	if (!Market || Region.IsNone())
	{
		bListingsDirty = bOrdersDirty = bSummaryDirty = true;
		return;
	}
	Market->RequestListings(Region, ListingsOffset);
	Market->RequestMyOrders(Region);
	if (!SelectedItem.IsNone())
	{
		Market->RequestItemSummary(Region, DAUIMarketPanelPrivate::ItemAssetId(SelectedItem));
	}
}

void UDAUIMarketPanel::RequestListingsPage(int32 NewOffset)
{
	UDAMarketComponent* Market = GetMarket();
	if (!Market || Region.IsNone())
	{
		return;
	}
	ListingsOffset = FMath::Max(NewOffset, 0);
	Market->RequestListings(Region, ListingsOffset);
}

void UDAUIMarketPanel::SelectItem(FName ItemId, int64 SuggestedPrice)
{
	SelectedItem = ItemId;
	bHasSummary = false;
	bSummaryDirty = bFormDirty = true;
	if (SuggestedPrice > 0 && PriceBox)
	{
		PriceBox->SetText(FText::FromString(FString::Printf(TEXT("%lld"), SuggestedPrice)));
	}
	UDAMarketComponent* Market = GetMarket();
	if (Market && !Region.IsNone() && !ItemId.IsNone())
	{
		Market->RequestItemSummary(Region, DAUIMarketPanelPrivate::ItemAssetId(ItemId));
	}
}

void UDAUIMarketPanel::SetFeedback(const FText& Text, bool bBad)
{
	if (FeedbackText)
	{
		FeedbackText->SetText(Text);
		FeedbackText->SetColorAndOpacity(FSlateColor(bBad ? DAUIBuild::BadColor() : FLinearColor::White));
	}
}

// ---- Buttons ----

void UDAUIMarketPanel::HandleButton(UDAUISlotButton* Button)
{
	if (!Button)
	{
		return;
	}
	UDAMarketComponent* Market = GetMarket();
	switch (Button->Group)
	{
	case GroupListing:
		if (Listings.IsValidIndex(Button->Index))
		{
			const FDAMarketListing& Row = Listings[Button->Index];
			SelectItem(Row.ItemId, Side == EDAMarketSide::Buy ? Row.BestAsk : Row.BestBid);
		}
		break;

	case GroupBag:
	{
		const ADAPlayerState* PlayerState = GetDAPlayerState();
		const UDAInventoryComponent* Inventory = PlayerState ? PlayerState->GetInventoryComponent() : nullptr;
		if (Inventory)
		{
			const TArray<FDAInventorySlot> Held = DAUIMarketLogic::AggregateHeld(Inventory->GetInventory().Slots);
			if (Held.IsValidIndex(Button->Index))
			{
				Side = EDAMarketSide::Sell;
				SelectItem(Held[Button->Index].ItemId, 0);
			}
		}
		break;
	}

	case GroupOrder:
		if (Market && !Region.IsNone() && Orders.IsValidIndex(Button->Index))
		{
			Market->RequestCancelOrder(Region, Orders[Button->Index].OrderId);
			Market->RequestMyOrders(Region);
		}
		break;

	case GroupSide:
		Side = Button->Index == 0 ? EDAMarketSide::Buy : EDAMarketSide::Sell;
		bFormDirty = true;
		break;

	case GroupPage:
		if (Button->Index == 0)
		{
			if (DAUIMarketLogic::HasPrevPage(ListingsOffset))
			{
				RequestListingsPage(DAUIMarketLogic::PrevOffset(ListingsOffset, PageSizeSeen));
			}
		}
		else if (DAUIMarketLogic::HasNextPage(Listings.Num(), PageSizeSeen))
		{
			RequestListingsPage(DAUIMarketLogic::NextOffset(ListingsOffset, Listings.Num()));
		}
		break;

	case GroupAction:
		if (!Market)
		{
			break;
		}
		if (Button->Index == ActionPlace)
		{
			const ADAPlayerState* PlayerState = GetDAPlayerState();
			const UDAWalletComponent* Wallet = PlayerState ? PlayerState->GetWalletComponent() : nullptr;
			DAUIMarketLogic::FOrderDraft Draft;
			Draft.ItemId = SelectedItem;
			Draft.Side = Side;
			Draft.PriceText = PriceBox ? PriceBox->GetText().ToString() : FString();
			Draft.QuantityText = QuantityBox ? QuantityBox->GetText().ToString() : FString();
			const DAUIMarketLogic::FDraftCheck Check = DAUIMarketLogic::CheckDraft(Draft, !Region.IsNone(), Wallet ? Wallet->GetCoins() : 0, HeldCount(SelectedItem));
			if (Check.IsValid())
			{
				Market->RequestPlaceOrder(Region, DAUIMarketPanelPrivate::ItemAssetId(SelectedItem), Side, Check.UnitPrice, Check.Quantity);
			}
			else
			{
				SetFeedback(DAUIMarketLogic::ProblemText(Check.Problem), true);
			}
		}
		else if (Button->Index == ActionCollect)
		{
			if (!Region.IsNone())
			{
				Market->RequestCollect(Region);
			}
		}
		else
		{
			RequestAll();
		}
		break;

	default:
		break;
	}
}

void UDAUIMarketPanel::HandleTextChanged(const FText& /*Text*/)
{
	bFormDirty = true;
}

// ---- Market events ----

void UDAUIMarketPanel::HandleRegionChanged(FName RegionId)
{
	Region = RegionId;
	ListingsOffset = 0;
	Listings.Reset();
	Orders.Reset();
	Claims = FDAMarketClaims();
	bHasSummary = false;
	bListingsDirty = bOrdersDirty = bSummaryDirty = bFormDirty = true;
	RequestAll();
}

void UDAUIMarketPanel::HandleRejected(EDAMarketResult Reason)
{
	SetFeedback(DAUIFormat::MarketResult(Reason), true);
}

void UDAUIMarketPanel::HandleOrderPlaced(const FDAMarketPlaceResult& Result)
{
	if (Result.Succeeded())
	{
		SetFeedback(DAUIMarketLogic::PlacedSummary(Result), false);
	}
	else
	{
		SetFeedback(DAUIFormat::MarketResult(Result.Result), true);
	}
	RequestAll();
}

void UDAUIMarketPanel::HandleItemSummary(const FDAMarketItemSummary& InSummary)
{
	if (InSummary.ItemId == SelectedItem)
	{
		Summary = InSummary;
		bHasSummary = true;
		bSummaryDirty = true;
	}
}

void UDAUIMarketPanel::HandleListings(FName RegionId, int32 Offset, const TArray<FDAMarketListing>& InListings)
{
	if (RegionId != Region)
	{
		return;
	}
	if (InListings.IsEmpty() && Offset > 0)
	{
		// Paged past the end: stay on the last page we had.
		ListingsOffset = DAUIMarketLogic::PrevOffset(Offset, PageSizeSeen);
		SetFeedback(LOCTEXT("NoMore", "No more items."), false);
		RequestListingsPage(ListingsOffset);
		return;
	}
	ListingsOffset = Offset;
	Listings = InListings;
	PageSizeSeen = FMath::Max(PageSizeSeen, InListings.Num());
	bListingsDirty = true;
}

void UDAUIMarketPanel::HandleMyOrders(FName RegionId, const TArray<FDAMarketOrder>& InOrders, const FDAMarketClaims& InClaims)
{
	if (RegionId != Region)
	{
		return;
	}
	Orders = InOrders;
	Claims = InClaims;
	bOrdersDirty = true;
}

void UDAUIMarketPanel::HandleTrade(const FDAMarketFill& Fill)
{
	const FText Name = ItemName(Fill.ItemId);
	SetFeedback(FText::Format(LOCTEXT("Traded", "Traded {0} x {1} at {2} each"),
		FText::AsNumber(Fill.Quantity), Name, DAUIFormat::Coins(Fill.UnitPrice)), false);
	if (UDAMarketComponent* Market = GetMarket())
	{
		if (!Region.IsNone())
		{
			Market->RequestMyOrders(Region);
		}
	}
}

void UDAUIMarketPanel::HandleCollected(const FDAMarketCollectResult& Result)
{
	SetFeedback(DAUIMarketLogic::CollectedSummary(Result, [this](const FDAMarketClaimItem& Item) { return ItemName(Item.ItemId); }), false);
	if (UDAMarketComponent* Market = GetMarket())
	{
		if (!Region.IsNone())
		{
			Market->RequestMyOrders(Region);
		}
	}
	bBagsDirty = bFormDirty = true;
}

void UDAUIMarketPanel::HandleInventorySlotChanged(int32 /*SlotIndex*/)
{
	bBagsDirty = bFormDirty = true;
}

void UDAUIMarketPanel::HandleCoinsChanged(int64 /*NewCoins*/)
{
	bFormDirty = true;
}

// ---- Drawing ----

void UDAUIMarketPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// The region can also change on the server before the replicated event reaches us; keep in step.
	if (const UDAMarketComponent* Market = GetMarket())
	{
		if (Market->GetCurrentRegion() != Region)
		{
			HandleRegionChanged(Market->GetCurrentRegion());
		}
	}

	if (bListingsDirty)
	{
		bListingsDirty = false;
		RebuildListings();
	}
	if (bSummaryDirty)
	{
		bSummaryDirty = false;
		RebuildSummary();
	}
	if (bBagsDirty)
	{
		bBagsDirty = false;
		RebuildBags();
	}
	if (bOrdersDirty)
	{
		bOrdersDirty = false;
		RebuildOrders();
	}
	if (bFormDirty)
	{
		bFormDirty = false;
		RefreshForm();
	}
}

void UDAUIMarketPanel::RebuildListings()
{
	if (!WidgetTree || !ListingsBox)
	{
		return;
	}
	DAUIBuild::Clear(ListingsBox);

	if (RegionText)
	{
		RegionText->SetText(Region.IsNone()
			? LOCTEXT("NoRegionHeader", "Stand in a market region to trade")
			: FText::Format(LOCTEXT("RegionHeader", "Market: {0}"), FText::FromName(Region)));
	}

	if (Region.IsNone())
	{
		ListingsBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("NoMarket", "No market here."), 12, DAUIBuild::DimTextColor()));
	}
	else if (Listings.IsEmpty())
	{
		ListingsBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("NothingListed", "Nothing is listed yet."), 12, DAUIBuild::DimTextColor()));
	}

	for (int32 i = 0; i < Listings.Num(); ++i)
	{
		const FDAMarketListing& Row = Listings[i];
		UTextBlock* Label = nullptr;
		UDAUISlotButton* Button = DAUIMarketPanelPrivate::MakeItemRow(*WidgetTree, this, Row.ItemId, GroupListing, i, Label, 200.f, 44.f);
		Label->SetText(FText::Format(LOCTEXT("ListingRow", "{0}\nbuy {1} | sell {2} | last {3}"),
			ItemName(Row.ItemId),
			Row.BestBid > 0 ? DAUIFormat::Coins(Row.BestBid) : LOCTEXT("None", "-"),
			Row.BestAsk > 0 ? DAUIFormat::Coins(Row.BestAsk) : LOCTEXT("None2", "-"),
			Row.LastTradePrice > 0 ? DAUIFormat::Coins(Row.LastTradePrice) : LOCTEXT("None3", "-")));
		DAUIBuild::SetButtonColor(Button, Row.ItemId == SelectedItem ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
		Button->OnSlotClicked.AddDynamic(this, &UDAUIMarketPanel::HandleButton);
		ListingsBox->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
	}

	if (PageText)
	{
		PageText->SetText(Listings.IsEmpty()
			? FText::GetEmpty()
			: FText::Format(LOCTEXT("PageRange", "{0}-{1}"), FText::AsNumber(ListingsOffset + 1), FText::AsNumber(ListingsOffset + Listings.Num())));
	}
	if (PrevButton)
	{
		PrevButton->SetIsEnabled(DAUIMarketLogic::HasPrevPage(ListingsOffset));
	}
	if (NextButton)
	{
		NextButton->SetIsEnabled(DAUIMarketLogic::HasNextPage(Listings.Num(), PageSizeSeen));
	}
}

void UDAUIMarketPanel::RebuildSummary()
{
	if (!WidgetTree || !SummaryBox)
	{
		return;
	}
	DAUIBuild::Clear(SummaryBox);

	if (SelectedText)
	{
		SelectedText->SetText(SelectedItem.IsNone() ? LOCTEXT("NoSelection", "Pick an item on the left or from your bags.") : ItemName(SelectedItem));
	}
	if (!bHasSummary)
	{
		return;
	}

	auto AddLevels = [this](const FText& Heading, const TArray<FDAMarketPriceLevel>& Levels)
	{
		SummaryBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, Heading, 12, DAUIBuild::AccentColor()));
		if (Levels.IsEmpty())
		{
			SummaryBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("NoLevels", "  none"), 12, DAUIBuild::DimTextColor()));
		}
		for (const FDAMarketPriceLevel& Level : Levels)
		{
			SummaryBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree,
				FText::Format(LOCTEXT("Level", "  {0} x {1}"), DAUIFormat::Coins(Level.UnitPrice), FText::AsNumber(Level.Quantity)), 12));
		}
	};
	AddLevels(LOCTEXT("Asks", "For sale (lowest first)"), Summary.Asks);
	AddLevels(LOCTEXT("Bids", "Wanted (highest first)"), Summary.Bids);
}

void UDAUIMarketPanel::RebuildBags()
{
	if (!WidgetTree || !BagsBox)
	{
		return;
	}
	DAUIBuild::Clear(BagsBox);

	const ADAPlayerState* PlayerState = GetDAPlayerState();
	const UDAInventoryComponent* Inventory = PlayerState ? PlayerState->GetInventoryComponent() : nullptr;
	if (!Inventory)
	{
		return;
	}
	const TArray<FDAInventorySlot> Held = DAUIMarketLogic::AggregateHeld(Inventory->GetInventory().Slots);
	if (Held.IsEmpty())
	{
		BagsBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("BagsEmpty", "Your bags are empty."), 12, DAUIBuild::DimTextColor()));
	}
	for (int32 i = 0; i < Held.Num(); ++i)
	{
		UTextBlock* Label = nullptr;
		UDAUISlotButton* Button = DAUIMarketPanelPrivate::MakeItemRow(*WidgetTree, this, Held[i].ItemId, GroupBag, i, Label, 150.f, 24.f);
		Label->SetText(FText::Format(LOCTEXT("BagRow", "{0} x {1}"), ItemName(Held[i].ItemId), FText::AsNumber(Held[i].Count)));
		DAUIBuild::SetButtonColor(Button, Held[i].ItemId == SelectedItem ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
		Button->OnSlotClicked.AddDynamic(this, &UDAUIMarketPanel::HandleButton);
		BagsBox->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
	}
}

void UDAUIMarketPanel::RebuildOrders()
{
	if (!WidgetTree || !OrdersBox)
	{
		return;
	}
	DAUIBuild::Clear(OrdersBox);

	if (Orders.IsEmpty())
	{
		OrdersBox->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("NoOrders", "No open orders."), 12, DAUIBuild::DimTextColor()));
	}
	for (int32 i = 0; i < Orders.Num(); ++i)
	{
		const FDAMarketOrder& Order = Orders[i];
		UTextBlock* Label = nullptr;
		UDAUISlotButton* Button = DAUIMarketPanelPrivate::MakeItemRow(*WidgetTree, this, Order.ItemId, GroupOrder, i, Label, 200.f, 44.f);
		Label->SetText(FText::Format(LOCTEXT("OrderRow", "{0} {1}  {2} each\n{3} of {4} left - click to cancel"),
			Order.Side == EDAMarketSide::Buy ? LOCTEXT("OrderBuy", "Buy") : LOCTEXT("OrderSell", "Sell"),
			ItemName(Order.ItemId),
			DAUIFormat::Coins(Order.UnitPrice),
			FText::AsNumber(Order.Remaining),
			FText::AsNumber(Order.Quantity)));
		Button->OnSlotClicked.AddDynamic(this, &UDAUIMarketPanel::HandleButton);
		OrdersBox->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
	}

	if (ClaimsText)
	{
		ClaimsText->SetText(DAUIMarketLogic::ClaimsSummary(Claims, [this](const FDAMarketClaimItem& Item) { return ItemName(Item.ItemId); }));
	}
	if (CollectButton)
	{
		CollectButton->SetIsEnabled(!Claims.IsEmpty());
	}
}

void UDAUIMarketPanel::RefreshForm()
{
	DAUIBuild::SetButtonColor(BuyButton, Side == EDAMarketSide::Buy ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
	DAUIBuild::SetButtonColor(SellButton, Side == EDAMarketSide::Sell ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());

	const ADAPlayerState* PlayerState = GetDAPlayerState();
	const UDAWalletComponent* Wallet = PlayerState ? PlayerState->GetWalletComponent() : nullptr;

	DAUIMarketLogic::FOrderDraft Draft;
	Draft.ItemId = SelectedItem;
	Draft.Side = Side;
	Draft.PriceText = PriceBox ? PriceBox->GetText().ToString() : FString();
	Draft.QuantityText = QuantityBox ? QuantityBox->GetText().ToString() : FString();
	const DAUIMarketLogic::FDraftCheck Check = DAUIMarketLogic::CheckDraft(Draft, !Region.IsNone(), Wallet ? Wallet->GetCoins() : 0, HeldCount(SelectedItem));

	if (PlaceButton)
	{
		PlaceButton->SetIsEnabled(Check.IsValid());
	}
	if (PreviewText)
	{
		if (!Check.IsValid())
		{
			PreviewText->SetText(DAUIMarketLogic::ProblemText(Check.Problem));
			PreviewText->SetColorAndOpacity(FSlateColor(DAUIBuild::DimTextColor()));
		}
		else
		{
			const FText Detail = Side == EDAMarketSide::Buy
				? FText::Format(LOCTEXT("PreviewBuy", "Up to {0} is held until the order fills. A listing fee applies to any part that waits on the book."), DAUIFormat::Coins(Check.Total))
				: FText::Format(LOCTEXT("PreviewSell", "Up to {0} before sales tax. Tax and any listing fee are set by the market."), DAUIFormat::Coins(Check.Total));
			PreviewText->SetText(Detail);
			PreviewText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		}
	}
}

#undef LOCTEXT_NAMESPACE
