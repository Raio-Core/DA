// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Journal/DAUIJournalWindow.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAUIWidgets.h"
#include "Discovery/DADiscoveryComponent.h"
#include "Discovery/DADiscoveryLogic.h"
#include "Journal/DAUIJournalLogic.h"

#define LOCTEXT_NAMESPACE "DAUIJournalWindow"

TSharedRef<SWidget> UDAUIJournalWindow::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UWidgetTree& Tree = *WidgetTree;
		UCanvasPanel* Canvas = Tree.ConstructWidget<UCanvasPanel>();
		UBorder* Frame = Tree.ConstructWidget<UBorder>();
		DAUIBuild::StyleWindow(Frame);
		Frame->SetPadding(FMargin(16.f));
		UCanvasPanelSlot* FrameSlot = Canvas->AddChildToCanvas(Frame);
		FrameSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		FrameSlot->SetAlignment(FVector2D(0.5, 0.5));
		FrameSlot->SetAutoSize(true);

		USizeBox* Size = Tree.ConstructWidget<USizeBox>();
		Size->SetWidthOverride(880.f);
		Size->SetHeightOverride(560.f);
		Frame->SetContent(Size);
		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
		Size->AddChild(Column);

		UHorizontalBox* Header = Tree.ConstructWidget<UHorizontalBox>();
		Header->AddChildToHorizontalBox(DAUIBuild::BoldText(Tree, LOCTEXT("Title", "Journal of Discoveries"), 20, DAUIBuild::AccentColor()))
			->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CloseButton = DAUIBuild::TextButton(Tree, LOCTEXT("Close", "Close (Esc)"));
		CloseButton->OnClicked.AddUniqueDynamic(this, &UDAUIJournalWindow::HandleCloseClicked);
		Header->AddChildToHorizontalBox(CloseButton);
		Column->AddChildToVerticalBox(Header);

		SummaryText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14, DAUIBuild::DimTextColor());
		Column->AddChildToVerticalBox(SummaryText)->SetPadding(FMargin(0.f, 4.f));
		Column->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 4.f, 0.f, 10.f));

		UHorizontalBox* Pages = Tree.ConstructWidget<UHorizontalBox>();
		Column->AddChildToVerticalBox(Pages)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		USizeBox* ListSize = Tree.ConstructWidget<USizeBox>();
		ListSize->SetWidthOverride(340.f);
		UScrollBox* ListScroll = Tree.ConstructWidget<UScrollBox>();
		RowList = Tree.ConstructWidget<UVerticalBox>();
		ListScroll->AddChild(RowList);
		ListSize->AddChild(ListScroll);
		Pages->AddChildToHorizontalBox(ListSize);

		UScrollBox* PageScroll = Tree.ConstructWidget<UScrollBox>();
		UVerticalBox* Page = Tree.ConstructWidget<UVerticalBox>();
		PageTitle = DAUIBuild::BoldText(Tree, FText::GetEmpty(), 18, DAUIBuild::AccentColor());
		PageTitle->SetAutoWrapText(true);
		Page->AddChildToVerticalBox(PageTitle)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		PageBody = DAUIBuild::Text(Tree, FText::GetEmpty(), 15);
		PageBody->SetAutoWrapText(true);
		Page->AddChildToVerticalBox(PageBody);
		PageScroll->AddChild(Page);
		UHorizontalBoxSlot* PageSlot = Pages->AddChildToHorizontalBox(PageScroll);
		PageSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		PageSlot->SetPadding(FMargin(20.f, 0.f, 0.f, 0.f));

		WidgetTree->RootWidget = Canvas;
	}
	return Super::RebuildWidget();
}

void UDAUIJournalWindow::ShowFor(UDADiscoveryComponent* InJournal, FName Page)
{
	Journal = InJournal;
	if (!Page.IsNone())
	{
		OpenPage = Page;
	}
	bShown = true;
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Redraw();
}

void UDAUIJournalWindow::Hide()
{
	bShown = false;
	SetVisibility(ESlateVisibility::Collapsed);
}

void UDAUIJournalWindow::HandleCloseClicked()
{
	Hide(); // The subsystem gives the mouse back when it sees the window gone.
}

void UDAUIJournalWindow::HandleRowClicked(UDAUISlotButton* Button)
{
	if (Button && RowPlaces.IsValidIndex(Button->Index))
	{
		OpenPage = RowPlaces[Button->Index];
		// Not now: redrawing would destroy the button that is still being clicked.
		bDirty = true;
	}
}

void UDAUIJournalWindow::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bDirty && bShown)
	{
		Redraw();
	}
}

void UDAUIJournalWindow::Redraw()
{
	bDirty = false;
	if (!RowList || !WidgetTree)
	{
		return;
	}
	const UDADiscoveryComponent* Known = Journal.Get();
	const FDADiscoveryCatalog& Catalog = FDADiscoveryCatalog::Get();
	DAUIBuild::Clear(RowList);
	RowPlaces.Reset();

	const TArray<FDADiscoveryEntry> None;
	const TArray<FDADiscoveryEntry>& Entries = Known ? Known->GetEntries() : None;
	int32 Found = 0;
	for (const FDADiscoveryEntry& Entry : Entries)
	{
		Found += Entry.Has(DADiscoveryState::Found) ? 1 : 0;
	}
	SummaryText->SetText(Entries.IsEmpty()
		? LOCTEXT("Empty", "Nothing yet. Walk away from the road and see what is there.")
		: FText::Format(LOCTEXT("Summary", "{0} of {1} places found"), Found, Catalog.GetPlaces().Num()));

	const FDADiscoveryEntry* Page = Known ? Known->FindEntry(OpenPage) : nullptr;
	for (const FDAUIJournalSection& Section : DAUIJournalLogic::MakeSections(Catalog, Entries))
	{
		UTextBlock* Heading = DAUIBuild::BoldText(*WidgetTree, Section.Heading, 15, Section.bDone ? DAUIBuild::GoodColor() : DAUIBuild::AccentColor());
		RowList->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0.f, 8.f, 0.f, 2.f));
		for (const FDAUIJournalRow& Row : Section.Rows)
		{
			UTextBlock* Label = nullptr;
			UDAUISlotButton* Button = DAUIBuild::SlotButton(*WidgetTree, 0, RowPlaces.Add(Row.PlaceId), Label, 310.f, 26.f);
			Label->SetText(Row.Label);
			Label->SetColorAndOpacity(FSlateColor(Row.bOpen ? DAUIBuild::TextColor() : DAUIBuild::DimTextColor()));
			if (Page && Row.PlaceId == Page->Id)
			{
				DAUIBuild::SetButtonColor(Button, DAUIBuild::SelectedColor());
			}
			Button->OnSlotClicked.AddUniqueDynamic(this, &UDAUIJournalWindow::HandleRowClicked);
			RowList->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 1.f));
		}
	}

	FText Title;
	FText Body;
	if (Page)
	{
		DAUIJournalLogic::MakePage(Catalog, *Page, Title, Body);
	}
	PageTitle->SetText(Title);
	PageBody->SetText(Body);
}

#undef LOCTEXT_NAMESPACE
