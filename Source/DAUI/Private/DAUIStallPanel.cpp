// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIStallPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Crafting/DAQualityEffects.h"
#include "DAPlayerState.h"
#include "DAUIFormat.h"
#include "DAUIMarketLogic.h"
#include "DAUIQuestLogic.h"
#include "DAUIStallLogic.h"
#include "Economy/DAWalletComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Loop/DAUILoopText.h"
#include "Skills/DASkillCatalogSubsystem.h"
#include "Stalls/DAStallComponent.h"
#include "World/DAWorldNames.h"

#define LOCTEXT_NAMESPACE "DAUIStallPanel"

namespace DAUIStallPanelPrivate
{
	FText TownName(FName Town)
	{
		return FText::FromString(FDAWorldNames::Get().RegionName(Town));
	}

	/** Words, then a crafted copy's maker, quality and history on lines of their own. Just Words without a mark. */
	FText WithMark(const FText& Words, const FDAItemProvenance& Mark)
	{
		return Mark.IsSet() ? FText::Format(LOCTEXT("WithMark", "{0}\n{1}"), Words, DAUILoopText::MakersMark(Mark)) : Words;
	}

	UVerticalBox* AddColumn(UWidgetTree& Tree, UHorizontalBox* Row, float Share)
	{
		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
		UHorizontalBoxSlot* ColumnSlot = Row->AddChildToHorizontalBox(DAUIBuild::Inset(Tree, Column, FMargin(8.f)));
		FSlateChildSize ColumnSize(ESlateSizeRule::Fill);
		ColumnSize.Value = Share;
		ColumnSlot->SetSize(ColumnSize);
		ColumnSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		return Column;
	}

	UVerticalBox* AddList(UWidgetTree& Tree, UVerticalBox* Column)
	{
		UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
		UVerticalBox* List = Tree.ConstructWidget<UVerticalBox>();
		Scroll->AddChild(List);
		Column->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		return List;
	}

	UTextBlock* AddLine(UWidgetTree& Tree, UVerticalBox* Column, const FText& Content, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* Line = DAUIBuild::Text(Tree, Content, Size, Color);
		Line->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(Line)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
		return Line;
	}

	/** Fills Box with Names and shows the one at Selected. */
	void FillChoices(UComboBoxString* Box, const TArray<FText>& Names, int32 Selected)
	{
		Box->ClearOptions();
		for (const FText& Name : Names)
		{
			Box->AddOption(Name.ToString());
		}
		Box->SetSelectedIndex(FMath::Clamp(Selected, 0, Names.Num() - 1));
	}
}

FText UDAUIStallPanel::GetTabTitle() const
{
	return LOCTEXT("Title", "Stalls");
}

// ---- Layout ----

UWidget* UDAUIStallPanel::BuildLayout(UWidgetTree& Tree)
{
	using namespace DAUIStallPanelPrivate;
	UVerticalBox* Page = Tree.ConstructWidget<UVerticalBox>();
	HeaderText = DAUIBuild::BoldText(Tree, FText::GetEmpty(), 16, DAUIBuild::AccentColor());
	Page->AddChildToVerticalBox(HeaderText)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	UHorizontalBox* Columns = Tree.ConstructWidget<UHorizontalBox>();
	Page->AddChildToVerticalBox(Columns)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// ---- For sale ----
	{
		UVerticalBox* Column = AddColumn(Tree, Columns, 1.4f);
		UHorizontalBox* Filters = Tree.ConstructWidget<UHorizontalBox>();
		auto AddFilter = [this, &Tree, Filters]()
		{
			UComboBoxString* Box = Tree.ConstructWidget<UComboBoxString>();
			Box->OnSelectionChanged.AddDynamic(this, &UDAUIStallPanel::HandleFilterChanged);
			UHorizontalBoxSlot* FilterSlot = Filters->AddChildToHorizontalBox(Box);
			FilterSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			FilterSlot->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
			return Box;
		};
		TownFilter = AddFilter();
		CategoryFilter = AddFilter();
		SkillFilter = AddFilter();
		SortFilter = AddFilter();
		Column->AddChildToVerticalBox(Filters)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		ListingsBox = AddList(Tree, Column);

		UHorizontalBox* Pager = Tree.ConstructWidget<UHorizontalBox>();
		UTextBlock* Label = nullptr;
		PrevButton = DAUIBuild::SlotButton(Tree, GroupPage, 0, Label, 70.f, 26.f);
		Label->SetText(LOCTEXT("Prev", "Back"));
		PrevButton->OnSlotClicked.AddDynamic(this, &UDAUIStallPanel::HandleButton);
		NextButton = DAUIBuild::SlotButton(Tree, GroupPage, 1, Label, 70.f, 26.f);
		Label->SetText(LOCTEXT("Next", "More"));
		NextButton->OnSlotClicked.AddDynamic(this, &UDAUIStallPanel::HandleButton);
		PageLabel = DAUIBuild::Text(Tree, FText::GetEmpty(), 12, DAUIBuild::DimTextColor());
		Pager->AddChildToHorizontalBox(PrevButton)->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
		Pager->AddChildToHorizontalBox(NextButton)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		Pager->AddChildToHorizontalBox(PageLabel)->SetVerticalAlignment(VAlign_Center);
		Column->AddChildToVerticalBox(Pager)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}

	// ---- Buy or sell ----
	{
		UVerticalBox* Column = AddColumn(Tree, Columns, 1.f);
		PickedText = AddLine(Tree, Column, FText::GetEmpty(), 14, FLinearColor::White);
		AddLine(Tree, Column, LOCTEXT("Quantity", "How many"), 12, DAUIBuild::DimTextColor());
		QuantityBox = Tree.ConstructWidget<UEditableTextBox>();
		QuantityBox->SetText(FText::FromString(TEXT("1")));
		QuantityBox->OnTextChanged.AddDynamic(this, &UDAUIStallPanel::HandleTextChanged);
		Column->AddChildToVerticalBox(QuantityBox)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
		AddLine(Tree, Column, LOCTEXT("Price", "Your price for one (250, or 1l 5s 2d)"), 12, DAUIBuild::DimTextColor());
		PriceBox = Tree.ConstructWidget<UEditableTextBox>();
		PriceBox->OnTextChanged.AddDynamic(this, &UDAUIStallPanel::HandleTextChanged);
		Column->AddChildToVerticalBox(PriceBox)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		QuoteText = AddLine(Tree, Column, FText::GetEmpty(), 12, FLinearColor::White);
		UTextBlock* Label = nullptr;
		TradeButton = DAUIBuild::SlotButton(Tree, GroupAction, ActionTrade, Label, 140.f, 30.f);
		TradeLabel = Label;
		TradeButton->OnSlotClicked.AddDynamic(this, &UDAUIStallPanel::HandleButton);
		Column->AddChildToVerticalBox(TradeButton)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		AddLine(Tree, Column, LOCTEXT("Bags", "Sell from your bags"), 13, DAUIBuild::AccentColor());
		BagsBox = AddList(Tree, Column);
	}

	// ---- Own listings ----
	{
		UVerticalBox* Column = AddColumn(Tree, Columns, 1.f);
		OwnHeader = AddLine(Tree, Column, FText::GetEmpty(), 14, DAUIBuild::AccentColor());
		OwnBox = AddList(Tree, Column);
		WaitingText = AddLine(Tree, Column, FText::GetEmpty(), 12, FLinearColor::White);
		UTextBlock* Label = nullptr;
		CollectButton = DAUIBuild::SlotButton(Tree, GroupAction, ActionCollect, Label, 140.f, 28.f);
		Label->SetText(LOCTEXT("Collect", "Collect"));
		CollectButton->OnSlotClicked.AddDynamic(this, &UDAUIStallPanel::HandleButton);
		Column->AddChildToVerticalBox(CollectButton)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
		UDAUISlotButton* Refresh = DAUIBuild::SlotButton(Tree, GroupAction, ActionRefresh, Label, 140.f, 28.f);
		Label->SetText(LOCTEXT("Refresh", "Refresh"));
		Refresh->OnSlotClicked.AddDynamic(this, &UDAUIStallPanel::HandleButton);
		Column->AddChildToVerticalBox(Refresh);
	}

	FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
	FeedbackText->SetAutoWrapText(true);
	Page->AddChildToVerticalBox(FeedbackText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	return Page;
}

// ---- Life ----

void UDAUIStallPanel::NativeConstruct()
{
	Super::NativeConstruct();
	Bind();
	bDataDirty = bBagsDirty = bFormDirty = true;
}

void UDAUIStallPanel::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UDAUIStallPanel::Bind()
{
	const ADAPlayerState* PlayerState = GetDAPlayerState();
	UDAStallComponent* StallSide = PlayerState ? PlayerState->FindComponentByClass<UDAStallComponent>() : nullptr;
	if (!StallSide || BoundStalls.Get() == StallSide)
	{
		return;
	}
	Unbind();
	StallSide->OnDataChanged.AddUniqueDynamic(this, &UDAUIStallPanel::HandleData);
	StallSide->OnReceipt.AddUniqueDynamic(this, &UDAUIStallPanel::HandleReceipt);
	if (UDAInventoryComponent* Bags = PlayerState->GetInventoryComponent())
	{
		Bags->OnSlotChanged.AddUniqueDynamic(this, &UDAUIStallPanel::HandleBagChanged);
	}
	if (UDAWalletComponent* Wallet = PlayerState->GetWalletComponent())
	{
		Wallet->OnCoinsChanged.AddUniqueDynamic(this, &UDAUIStallPanel::HandleCoinsChanged);
	}
	BoundStalls = StallSide;
	bDataDirty = bBagsDirty = bFormDirty = true;
}

void UDAUIStallPanel::Unbind()
{
	if (UDAStallComponent* StallSide = BoundStalls.Get())
	{
		StallSide->OnDataChanged.RemoveDynamic(this, &UDAUIStallPanel::HandleData);
		StallSide->OnReceipt.RemoveDynamic(this, &UDAUIStallPanel::HandleReceipt);
		// The bags and purse live on the same player state as the stall component they were bound with.
		const ADAPlayerState* PlayerState = Cast<ADAPlayerState>(StallSide->GetOwner());
		if (UDAInventoryComponent* Bags = PlayerState ? PlayerState->GetInventoryComponent() : nullptr)
		{
			Bags->OnSlotChanged.RemoveDynamic(this, &UDAUIStallPanel::HandleBagChanged);
		}
		if (UDAWalletComponent* Wallet = PlayerState ? PlayerState->GetWalletComponent() : nullptr)
		{
			Wallet->OnCoinsChanged.RemoveDynamic(this, &UDAUIStallPanel::HandleCoinsChanged);
		}
	}
	BoundStalls.Reset();
}

void UDAUIStallPanel::LookIn(FName Town)
{
	Query = FDAStallQuery();
	Query.Town = Town;
	PickedListing = 0;
	PickedItem = NAME_None;
	bDataDirty = bBagsDirty = bFormDirty = true;
}

void UDAUIStallPanel::OnPanelShown()
{
	bShown = true;
	Bind();
	bDataDirty = bBagsDirty = bFormDirty = true;
	DAUIBuild::SetFeedback(FeedbackText, FText::GetEmpty(), true);
	Search();
}

void UDAUIStallPanel::OnPanelHidden()
{
	bShown = false;
}

void UDAUIStallPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bShown || !ListingsBox)
	{
		return;
	}
	if (!BoundStalls.IsValid())
	{
		// The component can replicate after the window is made.
		Bind();
		if (BoundStalls.IsValid())
		{
			Search();
		}
	}
	if (bDataDirty)
	{
		bDataDirty = false;
		RedrawFilters();
		RedrawListings();
		RedrawOwn();
	}
	if (bBagsDirty)
	{
		bBagsDirty = false;
		RedrawBags();
	}
	if (bFormDirty)
	{
		bFormDirty = false;
		RedrawForm();
	}
}

// ---- Events ----

void UDAUIStallPanel::HandleData()
{
	const UDAStallComponent* StallSide = BoundStalls.Get();
	if (!StallSide)
	{
		return;
	}
	Query.Offset = StallSide->GetPage().Query.Offset;
	if (PickedListing != 0 && !FindPicked())
	{
		PickedListing = 0;
	}
	// The terms (crafted goods only or not) come with the data, so the bags list may change too.
	bDataDirty = bBagsDirty = bFormDirty = true;
}

void UDAUIStallPanel::HandleReceipt(const FDAStallReceipt& Receipt)
{
	const FText Words = DAUIStallLogic::ReceiptText(Receipt, NameOf(Receipt.ItemId));
	if (Receipt.Action != EDAStallAction::Browse || !Words.IsEmpty())
	{
		DAUIBuild::SetFeedback(FeedbackText, Words, Receipt.Result == EDAStallResult::Ok);
	}
}

void UDAUIStallPanel::HandleTextChanged(const FText& /*Text*/)
{
	bFormDirty = true;
}

void UDAUIStallPanel::HandleBagChanged(int32 /*SlotIndex*/)
{
	bBagsDirty = bFormDirty = true;
}

void UDAUIStallPanel::HandleCoinsChanged(int64 /*NewCoins*/)
{
	bFormDirty = true;
}

void UDAUIStallPanel::HandleFilterChanged(FString /*Choice*/, ESelectInfo::Type /*How*/)
{
	if (bFillingFilters)
	{
		return;
	}
	const int32 TownIndex = TownFilter->GetSelectedIndex();
	const int32 SkillIndex = SkillFilter->GetSelectedIndex();
	Query.Town = TownChoices.IsValidIndex(TownIndex) ? TownChoices[TownIndex] : NAME_None;
	Query.SkillId = SkillChoices.IsValidIndex(SkillIndex) ? SkillChoices[SkillIndex] : NAME_None;
	Query.Category = static_cast<EDAStallCategory>(FMath::Clamp(CategoryFilter->GetSelectedIndex(), 0, static_cast<int32>(EDAStallCategory::Other)));
	Query.Sort = static_cast<EDAStallSort>(FMath::Clamp(SortFilter->GetSelectedIndex(), 0, static_cast<int32>(EDAStallSort::EndingSoon)));
	Query.Offset = 0;
	Search();
}

void UDAUIStallPanel::HandleButton(UDAUISlotButton* Button)
{
	UDAStallComponent* StallSide = BoundStalls.Get();
	if (!Button || !StallSide)
	{
		return;
	}
	const FDAStallPage& Page = StallSide->GetPage();
	switch (Button->Group)
	{
	case GroupListing:
		if (Page.Rows.IsValidIndex(Button->Index))
		{
			PickedListing = Page.Rows[Button->Index].ListingId;
			PickedItem = NAME_None;
			QuantityBox->SetText(FText::FromString(TEXT("1")));
			bDataDirty = bBagsDirty = bFormDirty = true;
		}
		break;
	case GroupBag:
		if (ShownBags.IsValidIndex(Button->Index))
		{
			PickedListing = 0;
			PickedItem = ShownBags[Button->Index].ItemId;
			PickedWear = ShownBags[Button->Index].Wear;
			PickedMark = ShownBags[Button->Index].Provenance;
			QuantityBox->SetText(FText::FromString(FString::FromInt(ShownBags[Button->Index].Count)));
			bDataDirty = bBagsDirty = bFormDirty = true;
		}
		break;
	case GroupPage:
		Query.Offset = FMath::Max(0, Page.Query.Offset + (Button->Index == 0 ? -Page.PageSize : Page.PageSize));
		Search();
		break;
	case GroupTakeDown:
		if (StallSide->GetOwnerView().Listings.IsValidIndex(Button->Index))
		{
			StallSide->RequestCancel(StallSide->GetOwnerView().Listings[Button->Index].ListingId);
		}
		break;
	case GroupAction:
		if (Button->Index == ActionTrade)
		{
			Trade();
		}
		else if (Button->Index == ActionCollect)
		{
			StallSide->RequestCollect();
		}
		else
		{
			Search();
		}
		break;
	default:
		break;
	}
}

void UDAUIStallPanel::Search()
{
	if (UDAStallComponent* StallSide = BoundStalls.Get())
	{
		StallSide->RequestBrowse(Query);
	}
}

void UDAUIStallPanel::Trade()
{
	UDAStallComponent* StallSide = BoundStalls.Get();
	if (!StallSide)
	{
		return;
	}
	const FString QuantityTyped = QuantityBox->GetText().ToString();
	int32 Quantity = 0;
	int64 Coins = 0;
	FText Problem;
	if (const FDAStallRow* Row = FindPicked())
	{
		if (DAUIStallLogic::ParsePurchase(QuantityTyped, *Row, GetPurseCoins(), Quantity, Coins, Problem))
		{
			StallSide->RequestBuy(Row->ListingId, Quantity);
		}
	}
	else if (!PickedItem.IsNone())
	{
		if (IsPickedTooWorn())
		{
			Problem = DAUIStallLogic::ResultText(EDAStallResult::TooWorn);
		}
		else if (DAUIStallLogic::ParseSale(PriceBox->GetText().ToString(), QuantityTyped, CountPicked(), Coins, Quantity, Problem))
		{
			if (PickedMark.IsSet())
			{
				StallSide->RequestPostCopy(PickedItem, Coins, PickedMark.InstanceId);
			}
			else
			{
				StallSide->RequestPost(PickedItem, Quantity, Coins, PickedWear);
			}
		}
	}
	if (!Problem.IsEmpty())
	{
		DAUIBuild::SetFeedback(FeedbackText, Problem, false);
	}
}

// ---- Looking things up ----

const FDAStallRow* UDAUIStallPanel::FindPicked() const
{
	const UDAStallComponent* StallSide = BoundStalls.Get();
	return StallSide && PickedListing != 0
		? StallSide->GetPage().Rows.FindByPredicate([this](const FDAStallRow& Row) { return Row.ListingId == PickedListing; })
		: nullptr;
}

int32 UDAUIStallPanel::CountPicked() const
{
	const ADAPlayerState* PlayerState = GetDAPlayerState();
	const UDAInventoryComponent* Bags = PlayerState ? PlayerState->GetInventoryComponent() : nullptr;
	if (Bags && PickedMark.IsSet())
	{
		return Bags->GetInventory().FindMarkedCopy(PickedItem, PickedMark.InstanceId) != INDEX_NONE ? 1 : 0;
	}
	return Bags ? Bags->GetInventory().CountWornItem(PickedItem, PickedWear) : 0;
}

int64 UDAUIStallPanel::GetPurseCoins() const
{
	const ADAPlayerState* PlayerState = GetDAPlayerState();
	const UDAWalletComponent* Wallet = PlayerState ? PlayerState->GetWalletComponent() : nullptr;
	return Wallet ? Wallet->GetCoins() : 0;
}

FText UDAUIStallPanel::NameOf(FName ItemId) const
{
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	const UDAItemDefinition* Item = Catalog ? Catalog->FindItemDefinition(ItemId) : nullptr;
	return Item && !Item->DisplayName.IsEmpty() ? Item->DisplayName : FText::FromName(ItemId);
}

FText UDAUIStallPanel::NameOf(FName ItemId, int32 Wear, const FDAItemProvenance& Mark) const
{
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	const UDAItemDefinition* Item = Catalog ? Catalog->FindItemDefinition(ItemId) : nullptr;
	return DAUIStallLogic::NameWithWear(NameOf(ItemId), Wear, Item && Item->IsEquippable() ? FDAQualityEffects::Get().MaxDurability(Item->MaxDurability, Mark) : 0);
}

bool UDAUIStallPanel::IsPickedTooWorn() const
{
	const UDAStallComponent* StallSide = BoundStalls.Get();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	const UDAItemDefinition* Item = Catalog ? Catalog->FindItemDefinition(PickedItem) : nullptr;
	return StallSide && Item && FDAStallGoods::GetConditionPercent(*Item, PickedWear, PickedMark) < StallSide->GetOwnerView().MinConditionPercent;
}

void UDAUIStallPanel::EnsureGoods()
{
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!bGoodsBuilt && Catalog)
	{
		const UDASkillCatalogSubsystem* Skills = UDASkillCatalogSubsystem::Get(this);
		Goods.Build(*Catalog, Catalog->GetRecipeIds(), Skills ? &Skills->GetCatalog() : nullptr);
		bGoodsBuilt = true;
	}
}

// ---- Drawing ----

void UDAUIStallPanel::RedrawFilters()
{
	using namespace DAUIStallPanelPrivate;
	const UDAStallComponent* StallSide = BoundStalls.Get();
	TGuardValue<bool> Filling(bFillingFilters, true);

	// Towns with goods, the town the player is in, and whatever is picked now.
	TArray<FName> Towns = StallSide ? StallSide->GetPage().Towns : TArray<FName>();
	for (const FName Extra : {StallSide ? StallSide->GetOwnerView().Town : FName(), Query.Town})
	{
		if (!Extra.IsNone())
		{
			Towns.AddUnique(Extra);
		}
	}
	Towns.Sort([](const FName& A, const FName& B) { return FDAWorldNames::Get().RegionName(A) < FDAWorldNames::Get().RegionName(B); });
	Towns.Insert(NAME_None, 0);
	// Filling a list closes it, so leave it alone while nothing in it changed.
	const int32 TownIndex = FMath::Max(0, Towns.Find(Query.Town));
	if (Towns != TownChoices)
	{
		TownChoices = Towns;
		TArray<FText> Names;
		for (const FName Choice : TownChoices)
		{
			Names.Add(Choice.IsNone() ? LOCTEXT("AnyTown", "Every town") : TownName(Choice));
		}
		FillChoices(TownFilter, Names, TownIndex);
	}
	TownFilter->SetSelectedIndex(TownIndex);

	if (CategoryFilter->GetOptionCount() == 0)
	{
		TArray<FText> Categories;
		for (int32 Index = 0; Index <= static_cast<int32>(EDAStallCategory::Other); ++Index)
		{
			Categories.Add(DAUIStallLogic::CategoryText(static_cast<EDAStallCategory>(Index)));
		}
		FillChoices(CategoryFilter, Categories, 0);
		TArray<FText> Sorts;
		for (int32 Index = 0; Index <= static_cast<int32>(EDAStallSort::EndingSoon); ++Index)
		{
			Sorts.Add(DAUIStallLogic::SortText(static_cast<EDAStallSort>(Index)));
		}
		FillChoices(SortFilter, Sorts, 0);
		SkillChoices.Reset();
		SkillChoices.Add(NAME_None);
		TArray<FText> SkillNames = {LOCTEXT("AnySkill", "Any craft")};
		if (const UDASkillCatalogSubsystem* Skills = UDASkillCatalogSubsystem::Get(this))
		{
			for (const FDASkillSpec& Spec : Skills->GetCatalog().GetAll())
			{
				if (Spec.Category == EDASkillCategory::Crafting)
				{
					SkillChoices.Add(Spec.SkillId);
					SkillNames.Add(Spec.DisplayName);
				}
			}
		}
		FillChoices(SkillFilter, SkillNames, 0);
	}
	CategoryFilter->SetSelectedIndex(static_cast<int32>(Query.Category));
	SortFilter->SetSelectedIndex(static_cast<int32>(Query.Sort));
	SkillFilter->SetSelectedIndex(FMath::Max(0, SkillChoices.Find(Query.SkillId)));
}

void UDAUIStallPanel::RedrawListings()
{
	using namespace DAUIStallPanelPrivate;
	UWidgetTree& Tree = *WidgetTree;
	const UDAStallComponent* StallSide = BoundStalls.Get();
	const FDAStallPage Page = StallSide ? StallSide->GetPage() : FDAStallPage();
	const FDAStallOwnerView Terms = StallSide ? StallSide->GetOwnerView() : FDAStallOwnerView();
	HeaderText->SetText(Terms.Town.IsNone()
		? LOCTEXT("NoTown", "Go to a market stall in a town to trade")
		: FText::Format(LOCTEXT("TownHeader", "{0} market: {1} of {2} sellers, {3}% sales tax to the town"), TownName(Terms.Town),
			FText::AsNumber(Terms.Sellers), FText::AsNumber(Terms.SellerRoom), FText::AsNumber(Terms.SalesTaxBasisPoints / 100.0)));

	DAUIBuild::Clear(ListingsBox);
	if (Page.Rows.IsEmpty())
	{
		AddLine(Tree, ListingsBox, LOCTEXT("NothingForSale", "Nothing like that is for sale."), 13, DAUIBuild::DimTextColor());
	}
	for (int32 Index = 0; Index < Page.Rows.Num(); ++Index)
	{
		const FDAStallRow& Row = Page.Rows[Index];
		UTextBlock* Label = nullptr;
		UDAUISlotButton* Button = DAUIBuild::SlotButton(Tree, GroupListing, Index, Label, 260.f, 44.f);
		Label->SetText(WithMark(FText::Format(LOCTEXT("ListingRow", "{0} x {1}  -  {2} each\n{3}, {4}, stall {5}, {6} left"),
			FText::AsNumber(Row.Quantity), NameOf(Row.ItemId, Row.Wear, Row.Mark), DAUIFormat::Coins(Row.UnitPrice),
			Row.bMine ? LOCTEXT("You", "You") : FText::FromString(Row.SellerName), TownName(Row.Town), FText::AsNumber(Row.Stall + 1),
			DAUIQuestLogic::TimeLeft(Row.HoursLeft)), Row.Mark));
		DAUIBuild::SetButtonColor(Button, Row.ListingId == PickedListing ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
		Button->OnSlotClicked.AddDynamic(this, &UDAUIStallPanel::HandleButton);
		ListingsBox->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
	}
	PageLabel->SetText(DAUIStallLogic::PageText(Page));
	PrevButton->SetIsEnabled(Page.Query.Offset > 0);
	NextButton->SetIsEnabled(Page.Query.Offset + Page.Rows.Num() < Page.Total);
}

void UDAUIStallPanel::RedrawBags()
{
	EnsureGoods();
	UWidgetTree& Tree = *WidgetTree;
	const UDAStallComponent* StallSide = BoundStalls.Get();
	const bool bCraftedOnly = !StallSide || StallSide->GetOwnerView().bCraftedGoodsOnly;
	const ADAPlayerState* PlayerState = GetDAPlayerState();
	const UDAInventoryComponent* Bags = PlayerState ? PlayerState->GetInventoryComponent() : nullptr;
	ShownBags = Bags ? DAUIMarketLogic::AggregateHeld(Bags->GetInventory().Slots, true) : TArray<FDAInventorySlot>();
	ShownBags.RemoveAll([this, bCraftedOnly](const FDAInventorySlot& Held) { return bCraftedOnly && !Goods.IsCrafted(Held.ItemId); });

	DAUIBuild::Clear(BagsBox);
	if (ShownBags.IsEmpty())
	{
		DAUIStallPanelPrivate::AddLine(Tree, BagsBox, LOCTEXT("NothingToSell", "You carry no crafted goods."), 12, DAUIBuild::DimTextColor());
	}
	for (int32 Index = 0; Index < ShownBags.Num(); ++Index)
	{
		UTextBlock* Label = nullptr;
		UDAUISlotButton* Button = DAUIBuild::SlotButton(Tree, GroupBag, Index, Label, 180.f, 28.f);
		const FDAInventorySlot& Held = ShownBags[Index];
		Label->SetText(DAUIStallPanelPrivate::WithMark(FText::Format(LOCTEXT("BagRow", "{0} x {1}"), FText::AsNumber(Held.Count),
			NameOf(Held.ItemId, Held.Wear, Held.Provenance)), Held.Provenance));
		const bool bPicked = Held.ItemId == PickedItem && Held.Wear == PickedWear && Held.Provenance.InstanceId == PickedMark.InstanceId;
		DAUIBuild::SetButtonColor(Button, bPicked ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
		Button->OnSlotClicked.AddDynamic(this, &UDAUIStallPanel::HandleButton);
		BagsBox->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
	}
}

void UDAUIStallPanel::RedrawForm()
{
	const UDAStallComponent* StallSide = BoundStalls.Get();
	const FDAStallRow* Row = FindPicked();
	const FString QuantityTyped = QuantityBox->GetText().ToString();
	int32 Quantity = 0;
	int64 Coins = 0;
	FText Problem;
	bool bReady = false;
	PriceBox->SetIsEnabled(!Row);
	if (Row)
	{
		TradeLabel->SetText(LOCTEXT("Buy", "Buy"));
		PickedText->SetText(DAUIStallPanelPrivate::WithMark(FText::Format(LOCTEXT("BuyPicked", "Buy {0} from {1}"),
			NameOf(Row->ItemId, Row->Wear, Row->Mark), FText::FromString(Row->SellerName)), Row->Mark));
		if (Row->bMine)
		{
			Problem = DAUIStallLogic::ResultText(EDAStallResult::OwnListing);
		}
		else if (Row->Town != StallSide->GetOwnerView().Town)
		{
			Problem = DAUIStallLogic::ResultText(EDAStallResult::WrongTown);
		}
		else
		{
			bReady = DAUIStallLogic::ParsePurchase(QuantityTyped, *Row, GetPurseCoins(), Quantity, Coins, Problem);
		}
		QuoteText->SetText(bReady ? FText::Format(LOCTEXT("BuyQuote", "You pay {0}."), DAUIFormat::Coins(Coins)) : Problem);
	}
	else if (!PickedItem.IsNone() && StallSide)
	{
		TradeLabel->SetText(LOCTEXT("PutUp", "Put up for sale"));
		PickedText->SetText(DAUIStallPanelPrivate::WithMark(FText::Format(LOCTEXT("SellPicked", "Sell {0}"),
			NameOf(PickedItem, PickedWear, PickedMark)), PickedMark));
		if (IsPickedTooWorn())
		{
			Problem = DAUIStallLogic::ResultText(EDAStallResult::TooWorn);
		}
		else
		{
			bReady = DAUIStallLogic::ParseSale(PriceBox->GetText().ToString(), QuantityTyped, CountPicked(), Coins, Quantity, Problem);
		}
		if (bReady)
		{
			const FDAStallOwnerView& Terms = StallSide->GetOwnerView();
			const DAUIStallLogic::FQuote Quote = DAUIStallLogic::QuoteSale(Terms, Coins, Quantity);
			QuoteText->SetText(FText::Format(
				LOCTEXT("SellQuote", "Listing fee now: {0}, not refunded.\nTax when sold: {1}.\nYou get {2} if all of it sells. Up for {3}."),
				DAUIFormat::Coins(Quote.Fee), DAUIFormat::Coins(Quote.Tax), DAUIFormat::Coins(Quote.Takings), DAUIQuestLogic::TimeLeft(Terms.ListingWorldHours)));
		}
		else
		{
			QuoteText->SetText(Problem);
		}
	}
	else
	{
		TradeLabel->SetText(LOCTEXT("Trade", "Trade"));
		PickedText->SetText(LOCTEXT("NothingPicked", "Pick something for sale, or something from your bags."));
		QuoteText->SetText(FText::GetEmpty());
	}
	TradeButton->SetIsEnabled(bReady);
}

void UDAUIStallPanel::RedrawOwn()
{
	using namespace DAUIStallPanelPrivate;
	UWidgetTree& Tree = *WidgetTree;
	const UDAStallComponent* StallSide = BoundStalls.Get();
	const FDAStallOwnerView Own = StallSide ? StallSide->GetOwnerView() : FDAStallOwnerView();
	OwnHeader->SetText(FText::Format(LOCTEXT("OwnHeader", "Your listings ({0} of {1})"), FText::AsNumber(Own.Listings.Num()), FText::AsNumber(Own.MaxListings)));
	DAUIBuild::Clear(OwnBox);
	for (int32 Index = 0; Index < Own.Listings.Num(); ++Index)
	{
		const FDAStallRow& Row = Own.Listings[Index];
		UHorizontalBox* Line = Tree.ConstructWidget<UHorizontalBox>();
		UTextBlock* Words = DAUIBuild::Text(Tree, WithMark(FText::Format(LOCTEXT("OwnRow", "{0} x {1}\n{2} each, {3}, {4} left"), FText::AsNumber(Row.Quantity),
			NameOf(Row.ItemId, Row.Wear, Row.Mark), DAUIFormat::Coins(Row.UnitPrice), TownName(Row.Town), DAUIQuestLogic::TimeLeft(Row.HoursLeft)), Row.Mark), 12);
		Words->SetAutoWrapText(true);
		Line->AddChildToHorizontalBox(Words)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UTextBlock* Label = nullptr;
		UDAUISlotButton* TakeDown = DAUIBuild::SlotButton(Tree, GroupTakeDown, Index, Label, 80.f, 26.f);
		Label->SetText(LOCTEXT("TakeDown", "Take down"));
		TakeDown->OnSlotClicked.AddDynamic(this, &UDAUIStallPanel::HandleButton);
		Line->AddChildToHorizontalBox(TakeDown)->SetVerticalAlignment(VAlign_Center);
		OwnBox->AddChildToVerticalBox(DAUIBuild::Inset(Tree, Line))->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	}

	FText Waiting = Own.Waiting.IsEmpty()
		? LOCTEXT("NothingWaits", "Nothing waits for you here.")
		: DAUIMarketLogic::ClaimsSummary(Own.Waiting, [this](const FDAMarketClaimItem& Item) { return NameOf(Item.ItemId, Item.Wear); });
	if (!Own.WaitingElsewhere.IsEmpty())
	{
		TArray<FString> Names;
		for (const FName Other : Own.WaitingElsewhere)
		{
			Names.Add(TownName(Other).ToString());
		}
		Waiting = FText::Format(LOCTEXT("WaitsElsewhere", "{0}\nMore waits in {1}."), Waiting, FText::FromString(FString::Join(Names, TEXT(", "))));
	}
	WaitingText->SetText(Waiting);
	CollectButton->SetIsEnabled(!Own.Waiting.IsEmpty());
}

#undef LOCTEXT_NAMESPACE
