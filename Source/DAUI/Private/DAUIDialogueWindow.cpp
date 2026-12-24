// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIDialogueWindow.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAQuestComponent.h"
#include "DAUIFormat.h"
#include "DAUIQuestLogic.h"
#include "DAUIShopLogic.h"
#include "DAUIWidgets.h"
#include "GameFramework/PlayerState.h"
#include "Hire/DAHireComponent.h"
#include "Loop/DAUILoopText.h"
#include "Shops/DAShopComponent.h"

#define LOCTEXT_NAMESPACE "DAUIDialogueWindow"

namespace
{
	/** Seconds between one line appearing and the next. */
	constexpr float LineRevealInterval = 0.22f;
	/** Seconds the window takes to fade in. */
	constexpr float FadeInSeconds = 0.15f;
	constexpr float WindowWidth = 780.f;

	/** A short marker before each line so the topics read at a glance even without colour. */
	FText TopicMarker(EDADialogueTopic Topic)
	{
		switch (Topic)
		{
		case EDADialogueTopic::Accusation: return LOCTEXT("MarkAccuse", "!");
		case EDADialogueTopic::Quest:      return LOCTEXT("MarkQuest", "?");
		case EDADialogueTopic::Memory:     return LOCTEXT("MarkMemory", "~");
		default:                           return LOCTEXT("MarkSay", "-");
		}
	}
}

UDAQuestComponent* UDAUIDialogueWindow::FindQuests() const
{
	const APlayerState* PS = GetOwningPlayerState();
	return PS ? PS->FindComponentByClass<UDAQuestComponent>() : nullptr;
}

UDAHireComponent* UDAUIDialogueWindow::FindHire() const
{
	const APlayerState* PS = GetOwningPlayerState();
	return PS ? PS->FindComponentByClass<UDAHireComponent>() : nullptr;
}

UDAShopComponent* UDAUIDialogueWindow::FindShop() const
{
	const APlayerState* PS = GetOwningPlayerState();
	return PS ? PS->FindComponentByClass<UDAShopComponent>() : nullptr;
}

TSharedRef<SWidget> UDAUIDialogueWindow::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UWidgetTree& Tree = *WidgetTree;
		UCanvasPanel* Canvas = Tree.ConstructWidget<UCanvasPanel>();

		UBorder* Frame = Tree.ConstructWidget<UBorder>();
		DAUIBuild::StyleWindow(Frame);
		Frame->SetPadding(FMargin(20.f, 16.f));

		USizeBox* Size = Tree.ConstructWidget<USizeBox>();
		Size->SetWidthOverride(WindowWidth);
		Frame->AddChild(Size);

		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
		Size->AddChild(Column);

		// Name, calling, farewell.
		UHorizontalBox* Header = Tree.ConstructWidget<UHorizontalBox>();
		NameText = DAUIBuild::BoldText(Tree, FText::GetEmpty(), 22, DAUIBuild::AccentColor());
		Header->AddChildToHorizontalBox(NameText)->SetVerticalAlignment(VAlign_Bottom);
		TitleText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14, DAUIBuild::DimTextColor());
		UHorizontalBoxSlot* TitleSlot = Header->AddChildToHorizontalBox(TitleText);
		TitleSlot->SetVerticalAlignment(VAlign_Bottom);
		TitleSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 3.f));
		Header->AddChildToHorizontalBox(Tree.ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		FarewellButton = DAUIBuild::TextButton(Tree, LOCTEXT("Farewell", "Farewell  (Esc)"), 13);
		Header->AddChildToHorizontalBox(FarewellButton)->SetVerticalAlignment(VAlign_Center);
		Column->AddChildToVerticalBox(Header);
		Column->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 8.f));

		// What they say.
		USizeBox* LinesSize = Tree.ConstructWidget<USizeBox>();
		LinesSize->SetMaxDesiredHeight(300.f);
		UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
		LinesBox = Tree.ConstructWidget<UVerticalBox>();
		Scroll->AddChild(LinesBox);
		LinesSize->AddChild(Scroll);
		Column->AddChildToVerticalBox(LinesSize);

		// Work to hand in to this NPC.
		TurnInBox = Tree.ConstructWidget<UVerticalBox>();
		Column->AddChildToVerticalBox(TurnInBox)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

		// Their shop, if they keep one.
		ShopBox = Tree.ConstructWidget<UVerticalBox>();
		ShopBox->SetVisibility(ESlateVisibility::Collapsed);
		Column->AddChildToVerticalBox(ShopBox)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

		Column->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 8.f));

		// Hire.
		UHorizontalBox* HireRow = Tree.ConstructWidget<UHorizontalBox>();
		HireRow->AddChildToHorizontalBox(DAUIBuild::Text(Tree, LOCTEXT("HireAsk", "Ask their wage:"), 14, DAUIBuild::DimTextColor()))
			->SetVerticalAlignment(VAlign_Center);
		for (const EDAHireTask Task : { EDAHireTask::Labour, EDAHireTask::Guard })
		{
			UTextBlock* Label = nullptr;
			UDAUISlotButton* Button = DAUIBuild::SlotButton(Tree, GroupHireTask, static_cast<int32>(Task), Label, 110.f, 28.f);
			Label->SetText(Task == EDAHireTask::Labour ? LOCTEXT("AskLabour", "To labour") : LOCTEXT("AskGuard", "To stand guard"));
			Label->SetJustification(ETextJustify::Center);
			Button->OnSlotClicked.AddDynamic(this, &UDAUIDialogueWindow::HandleSlotClicked);
			HireRow->AddChildToHorizontalBox(Button)->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		}
		Column->AddChildToVerticalBox(HireRow);

		// Their price, once asked.
		UHorizontalBox* Quote = Tree.ConstructWidget<UHorizontalBox>();
		QuoteText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
		Quote->AddChildToHorizontalBox(QuoteText)->SetVerticalAlignment(VAlign_Center);
		Quote->AddChildToHorizontalBox(Tree.ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		for (const int32 Step : { -1, 1 })
		{
			UTextBlock* Label = nullptr;
			UDAUISlotButton* Button = DAUIBuild::SlotButton(Tree, GroupDays, Step, Label, 28.f, 28.f);
			Label->SetText(Step < 0 ? LOCTEXT("Less", "<") : LOCTEXT("More", ">"));
			Label->SetJustification(ETextJustify::Center);
			Button->OnSlotClicked.AddDynamic(this, &UDAUIDialogueWindow::HandleSlotClicked);
			if (Step < 0)
			{
				Quote->AddChildToHorizontalBox(Button)->SetVerticalAlignment(VAlign_Center);
				DaysText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
				DaysText->SetMinDesiredWidth(70.f);
				DaysText->SetJustification(ETextJustify::Center);
				Quote->AddChildToHorizontalBox(DaysText)->SetVerticalAlignment(VAlign_Center);
			}
			else
			{
				Quote->AddChildToHorizontalBox(Button)->SetVerticalAlignment(VAlign_Center);
			}
		}
		TotalText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14, DAUIBuild::AccentColor());
		TotalText->SetMinDesiredWidth(110.f);
		TotalText->SetJustification(ETextJustify::Right);
		Quote->AddChildToHorizontalBox(TotalText)->SetVerticalAlignment(VAlign_Center);
		HireButton = DAUIBuild::TextButton(Tree, LOCTEXT("Hire", "Hire"), 14);
		Quote->AddChildToHorizontalBox(HireButton)->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		QuoteRow = Quote;
		QuoteRow->SetVisibility(ESlateVisibility::Collapsed);
		Column->AddChildToVerticalBox(Quote)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

		FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 13);
		FeedbackText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(FeedbackText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

		UCanvasPanelSlot* FrameSlot = Canvas->AddChildToCanvas(Frame);
		FrameSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
		FrameSlot->SetAlignment(FVector2D(0.5f, 1.f));
		FrameSlot->SetPosition(FVector2D(0.f, -48.f));
		FrameSlot->SetAutoSize(true);

		WidgetTree->RootWidget = Canvas;
	}
	return Super::RebuildWidget();
}

void UDAUIDialogueWindow::NativeConstruct()
{
	Super::NativeConstruct();
	FarewellButton->OnClicked.AddUniqueDynamic(this, &UDAUIDialogueWindow::HandleFarewell);
	HireButton->OnClicked.AddUniqueDynamic(this, &UDAUIDialogueWindow::HandleConfirmHire);
}

void UDAUIDialogueWindow::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UDAUIDialogueWindow::Bind()
{
	UDAQuestComponent* Quests = FindQuests();
	if (Quests && BoundQuests.Get() != Quests)
	{
		if (UDAQuestComponent* Old = BoundQuests.Get())
		{
			Old->OnQuestResult.RemoveDynamic(this, &UDAUIDialogueWindow::HandleQuestResult);
			Old->OnQuestsChanged.RemoveDynamic(this, &UDAUIDialogueWindow::HandleQuestsChanged);
		}
		Quests->OnQuestResult.AddUniqueDynamic(this, &UDAUIDialogueWindow::HandleQuestResult);
		Quests->OnQuestsChanged.AddUniqueDynamic(this, &UDAUIDialogueWindow::HandleQuestsChanged);
		BoundQuests = Quests;
	}
	UDAHireComponent* Hire = FindHire();
	if (Hire && BoundHire.Get() != Hire)
	{
		if (UDAHireComponent* Old = BoundHire.Get())
		{
			Old->OnQuoteReceived.RemoveDynamic(this, &UDAUIDialogueWindow::HandleQuote);
			Old->OnHireResult.RemoveDynamic(this, &UDAUIDialogueWindow::HandleHireResult);
		}
		Hire->OnQuoteReceived.AddUniqueDynamic(this, &UDAUIDialogueWindow::HandleQuote);
		Hire->OnHireResult.AddUniqueDynamic(this, &UDAUIDialogueWindow::HandleHireResult);
		BoundHire = Hire;
	}
	UDAShopComponent* Shop = FindShop();
	if (Shop && BoundShop.Get() != Shop)
	{
		if (UDAShopComponent* Old = BoundShop.Get())
		{
			Old->OnShopViewReceived.RemoveDynamic(this, &UDAUIDialogueWindow::HandleShopView);
			Old->OnShopResult.RemoveDynamic(this, &UDAUIDialogueWindow::HandleShopResult);
		}
		Shop->OnShopViewReceived.AddUniqueDynamic(this, &UDAUIDialogueWindow::HandleShopView);
		Shop->OnShopResult.AddUniqueDynamic(this, &UDAUIDialogueWindow::HandleShopResult);
		BoundShop = Shop;
	}
}

void UDAUIDialogueWindow::Unbind()
{
	if (UDAQuestComponent* Quests = BoundQuests.Get())
	{
		Quests->OnQuestResult.RemoveDynamic(this, &UDAUIDialogueWindow::HandleQuestResult);
		Quests->OnQuestsChanged.RemoveDynamic(this, &UDAUIDialogueWindow::HandleQuestsChanged);
	}
	if (UDAHireComponent* Hire = BoundHire.Get())
	{
		Hire->OnQuoteReceived.RemoveDynamic(this, &UDAUIDialogueWindow::HandleQuote);
		Hire->OnHireResult.RemoveDynamic(this, &UDAUIDialogueWindow::HandleHireResult);
	}
	if (UDAShopComponent* Shop = BoundShop.Get())
	{
		Shop->OnShopViewReceived.RemoveDynamic(this, &UDAUIDialogueWindow::HandleShopView);
		Shop->OnShopResult.RemoveDynamic(this, &UDAUIDialogueWindow::HandleShopResult);
	}
	BoundQuests.Reset();
	BoundHire.Reset();
	BoundShop.Reset();
}

void UDAUIDialogueWindow::NotifyHidden()
{
	Unbind();
	PendingAccepts.Reset();
}

void UDAUIDialogueWindow::ShowDialogue(const FDADialogueResult& Dialogue)
{
	// Talking to someone new starts over; the same NPC again keeps the hire terms the player was looking at.
	const bool bSameNpc = Dialogue.Npc.IsValid() && Dialogue.Npc == Current.Npc;
	Current = Dialogue;
	LineQuestIds = DAUIQuestLogic::QuestIdsPerLine(Current);
	if (!bSameNpc)
	{
		bHaveQuote = false;
		QuotedWage = 0;
		HireDays = 3;
		TakenHere.Reset();
		PendingAccepts.Reset();
		bHaggling = false;
		bHaveShop = false;
	}
	Bind();
	// Talking to a shopkeeper sends their shop as well; it may have arrived before this dialogue.
	if (const UDAShopComponent* Shop = FindShop(); Shop && Current.Npc.IsValid() && Shop->GetLastView().Npc == Current.Npc)
	{
		ShopView = Shop->GetLastView();
		bHaveShop = true;
	}

	// Build the tree first if it does not exist yet (the window can be filled before it is added to the screen).
	TakeWidget();
	NameText->SetText(FText::FromString(Current.NpcName));
	TitleText->SetText(FText::FromString(Current.NpcTitle));
	DAUIBuild::SetFeedback(FeedbackText, FText::GetEmpty(), true);
	RebuildLines();
	RebuildTurnIns();
	RebuildShop();
	RefreshQuote();
	FadeIn = bSameNpc ? FadeInSeconds : 0.f;
	SetRenderOpacity(bSameNpc ? 1.f : 0.f);
}

void UDAUIDialogueWindow::RebuildLines()
{
	UWidgetTree& Tree = *WidgetTree;
	DAUIBuild::Clear(LinesBox);
	LineWidgets.Reset();
	AcceptButtons.Reset();
	AcceptLabels.Reset();

	if (Current.Lines.IsEmpty())
	{
		UTextBlock* Silent = DAUIBuild::Text(Tree, LOCTEXT("Silent", "They have nothing to say to you."), 15, DAUIBuild::DimTextColor());
		LinesBox->AddChildToVerticalBox(Silent);
		LineWidgets.Add(Silent);
		AcceptButtons.Add(nullptr);
		AcceptLabels.Add(nullptr);
	}

	for (int32 i = 0; i < Current.Lines.Num(); ++i)
	{
		const FDADialogueLine& Line = Current.Lines[i];
		const FLinearColor Color = DAUIQuestLogic::TopicColor(Line.Topic);

		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		UTextBlock* Marker = DAUIBuild::BoldText(Tree, TopicMarker(Line.Topic), 15, Color);
		Marker->SetMinDesiredWidth(16.f);
		Row->AddChildToHorizontalBox(Marker)->SetVerticalAlignment(VAlign_Top);

		UTextBlock* Words = DAUIBuild::Text(Tree, FText::FromString(Line.Text), 15, Color);
		Words->SetAutoWrapText(true);
		UHorizontalBoxSlot* WordsSlot = Row->AddChildToHorizontalBox(Words);
		WordsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		WordsSlot->SetVerticalAlignment(VAlign_Center);

		UDAUISlotButton* Accept = nullptr;
		UTextBlock* AcceptLabel = nullptr;
		const int64 QuestId = LineQuestIds.IsValidIndex(i) ? LineQuestIds[i] : 0;
		if (QuestId != 0)
		{
			Accept = DAUIBuild::SlotButton(Tree, GroupAccept, i, AcceptLabel, 96.f, 28.f);
			AcceptLabel->SetJustification(ETextJustify::Center);
			const bool bTaken = TakenHere.Contains(QuestId);
			AcceptLabel->SetText(bTaken ? LOCTEXT("Taken", "Taken") : LOCTEXT("Accept", "Accept"));
			Accept->SetIsEnabled(!bTaken);
			Accept->OnSlotClicked.AddDynamic(this, &UDAUIDialogueWindow::HandleSlotClicked);
			UHorizontalBoxSlot* AcceptSlot = Row->AddChildToHorizontalBox(Accept);
			AcceptSlot->SetVerticalAlignment(VAlign_Center);
			AcceptSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		}

		LinesBox->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 3.f));
		Row->SetVisibility(ESlateVisibility::Collapsed);
		LineWidgets.Add(Row);
		AcceptButtons.Add(Accept);
		AcceptLabels.Add(AcceptLabel);
	}

	RevealedLines = 0;
	RevealTimer = LineRevealInterval; // first line at once
}

void UDAUIDialogueWindow::RebuildTurnIns()
{
	UWidgetTree& Tree = *WidgetTree;
	DAUIBuild::Clear(TurnInBox);
	TurnInIds.Reset();

	const UDAQuestComponent* Quests = FindQuests();
	if (!Quests || Current.NpcName.IsEmpty())
	{
		return;
	}
	// The log only knows the giver by name; the server checks the real giver (and distance, if configured) on turn-in.
	for (const FDAQuestView& Quest : Quests->GetActiveView())
	{
		if (Quest.GiverName != Current.NpcName || !DAUIQuestLogic::CanTurnIn(Quest))
		{
			continue;
		}
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		UTextBlock* Label = DAUIBuild::Text(Tree,
			FText::Format(LOCTEXT("HandOver", "Hand over: {0}  ({1})"), FText::FromString(Quest.Title), DAUIFormat::Coins(Quest.RewardCoins)),
			14, DAUIBuild::AccentColor());
		Label->SetAutoWrapText(true);
		UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(Label);
		LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LabelSlot->SetVerticalAlignment(VAlign_Center);

		UTextBlock* ButtonLabel = nullptr;
		UDAUISlotButton* Button = DAUIBuild::SlotButton(Tree, GroupTurnIn, TurnInIds.Num(), ButtonLabel, 96.f, 28.f);
		ButtonLabel->SetText(LOCTEXT("TurnIn", "Turn in"));
		ButtonLabel->SetJustification(ETextJustify::Center);
		Button->OnSlotClicked.AddDynamic(this, &UDAUIDialogueWindow::HandleSlotClicked);
		Row->AddChildToHorizontalBox(Button)->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));

		TurnInBox->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 2.f));
		TurnInIds.Add(Quest.QuestId);
	}
}

void UDAUIDialogueWindow::RefreshQuote()
{
	if (!QuoteRow)
	{
		return;
	}
	QuoteRow->SetVisibility(bHaveQuote ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bHaveQuote)
	{
		return;
	}
	HireDays = DAUIQuestLogic::ClampHireDays(HireDays);
	QuoteText->SetText(FText::Format(LOCTEXT("Quote", "{0}: {1} a day, paid up front."),
		DAUIQuestLogic::HireTask(QuoteTask), DAUIFormat::Coins(QuotedWage)));
	DaysText->SetText(FText::Format(LOCTEXT("Days", "{0} {0}|plural(one=day,other=days)"), HireDays));
	TotalText->SetText(FText::Format(LOCTEXT("Total", "= {0}"), DAUIFormat::Coins(DAUIQuestLogic::HireTotal(QuotedWage, HireDays))));
}

FText UDAUIDialogueWindow::ShopItemName(FName ItemId) const
{
	const FDAShopEntry* Entry = ShopView.Entries.FindByPredicate([ItemId](const FDAShopEntry& E) { return E.ItemId == ItemId; });
	return Entry && !Entry->DisplayName.IsEmpty() ? Entry->DisplayName : FText::FromName(ItemId);
}

void UDAUIDialogueWindow::RebuildShop()
{
	if (!ShopBox)
	{
		return;
	}
	UWidgetTree& Tree = *WidgetTree;
	DAUIBuild::Clear(ShopBox);
	CopyOffers.Reset();
	const bool bShow = bHaveShop && ShopView.Npc == Current.Npc;
	ShopBox->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow)
	{
		return;
	}

	UHorizontalBox* Header = Tree.ConstructWidget<UHorizontalBox>();
	Header->AddChildToHorizontalBox(DAUIBuild::BoldText(Tree, LOCTEXT("Trade", "Trade"), 15, DAUIBuild::AccentColor()))->SetVerticalAlignment(VAlign_Center);
	UTextBlock* Hours = DAUIBuild::Text(Tree, DAUIShopLogic::Hours(ShopView), 13, DAUIBuild::DimTextColor());
	Header->AddChildToHorizontalBox(Hours)->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	if (ShopView.bFriend)
	{
		Header->AddChildToHorizontalBox(DAUIBuild::Text(Tree, LOCTEXT("Friend", "A friend's price"), 13, DAUIBuild::AccentColor()))
			->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	}
	if (ShopView.RenownPercent != 0)
	{
		const bool bGood = ShopView.RenownPercent > 0;
		Header->AddChildToHorizontalBox(DAUIBuild::Text(Tree,
			FText::Format(bGood ? LOCTEXT("RenownGood", "Your good name: {0}% better") : LOCTEXT("RenownBad", "Your bad name: {0}% worse"),
				FText::AsNumber(FMath::Abs(ShopView.RenownPercent))), 13, bGood ? DAUIBuild::AccentColor() : DAUIBuild::BadColor()))
			->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	}
	Header->AddChildToHorizontalBox(Tree.ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	if (ShopView.BargainSecondsLeft > 0.f)
	{
		Header->AddChildToHorizontalBox(DAUIBuild::Text(Tree, LOCTEXT("Bargain", "Your bargain holds for now"), 13, DAUIBuild::AccentColor()))
			->SetVerticalAlignment(VAlign_Center);
	}
	else if (ShopView.bOpen)
	{
		UTextBlock* HaggleLabel = nullptr;
		UDAUISlotButton* Haggle = DAUIBuild::SlotButton(Tree, GroupHaggle, 0, HaggleLabel, 80.f, 26.f);
		HaggleLabel->SetText(LOCTEXT("Haggle", "Haggle"));
		HaggleLabel->SetJustification(ETextJustify::Center);
		Haggle->OnSlotClicked.AddDynamic(this, &UDAUIDialogueWindow::HandleSlotClicked);
		Header->AddChildToHorizontalBox(Haggle)->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	}
	ShopBox->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

	auto AddShopRow = [this, &Tree](const FDAShopEntry& Entry, const FText& TermsText, int32 Group, int32 ButtonIndex, const FText& ButtonText, bool bEnabled)
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		UTextBlock* Name = DAUIBuild::Text(Tree, Entry.DisplayName.IsEmpty() ? FText::FromName(Entry.ItemId) : Entry.DisplayName, 14);
		Name->SetMinDesiredWidth(170.f);
		Row->AddChildToHorizontalBox(Name)->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Terms = DAUIBuild::Text(Tree, TermsText, 13, DAUIBuild::DimTextColor());
		Terms->SetAutoWrapText(true);
		UHorizontalBoxSlot* TermsSlot = Row->AddChildToHorizontalBox(Terms);
		TermsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TermsSlot->SetVerticalAlignment(VAlign_Center);

		UTextBlock* Label = nullptr;
		UDAUISlotButton* Button = DAUIBuild::SlotButton(Tree, Group, ButtonIndex, Label, 80.f, 26.f);
		Label->SetText(ButtonText);
		Label->SetJustification(ETextJustify::Center);
		Button->SetIsEnabled(bEnabled);
		Button->OnSlotClicked.AddDynamic(this, &UDAUIDialogueWindow::HandleSlotClicked);
		Row->AddChildToHorizontalBox(Button)->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		ShopBox->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 2.f));
	};
	// Crafted copies, each with its mark and a price for its quality.
	auto AddCopyRows = [this, &AddShopRow](const FDAShopEntry& Entry, const TArray<FDAShopCopy>& Copies, bool bBuying)
	{
		for (const FDAShopCopy& Copy : Copies)
		{
			if (Copy.Price <= 0)
			{
				continue;
			}
			FCopyOffer& Offer = CopyOffers.AddDefaulted_GetRef();
			Offer.ItemId = Entry.ItemId;
			Offer.Copy = Copy.Mark.InstanceId;
			Offer.Price = Copy.Price;
			const FText Terms = FText::Format(bBuying ? LOCTEXT("CopyForSale", "{0}\nFor sale, {1}") : LOCTEXT("CopyWanted", "{0}\nYours, they pay {1}"),
				DAUILoopText::MakersMark(Copy.Mark), DAUIFormat::Coins(Copy.Price));
			AddShopRow(Entry, Terms, bBuying ? GroupShopBuyCopy : GroupShopSellCopy, CopyOffers.Num() - 1,
				bBuying ? LOCTEXT("BuyCopy", "Buy") : LOCTEXT("SellCopy", "Sell"), DAUIShopLogic::CanTradeCopy(ShopView, Copy, bBuying));
		}
	};

	for (int32 i = 0; i < ShopView.Entries.Num(); ++i)
	{
		const FDAShopEntry& Entry = ShopView.Entries[i];
		const FText SaleText = DAUIShopLogic::ForSale(Entry);
		const FText WantText = DAUIShopLogic::Wanted(Entry);
		if (!SaleText.IsEmpty() || !WantText.IsEmpty())
		{
			const bool bSells = !SaleText.IsEmpty();
			AddShopRow(Entry, bSells ? SaleText : WantText, bSells ? GroupShopBuy : GroupShopSell, i, bSells ? LOCTEXT("BuyOne", "Buy 1") : LOCTEXT("SellOne", "Sell 1"),
				bSells ? DAUIShopLogic::CanBuy(ShopView, Entry) : DAUIShopLogic::CanSell(ShopView, Entry));
		}
		AddCopyRows(Entry, Entry.CopiesForSale, true);
		AddCopyRows(Entry, Entry.PlayerCopies, false);
	}
}

void UDAUIDialogueWindow::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (FadeIn < FadeInSeconds)
	{
		FadeIn = FMath::Min(FadeIn + InDeltaTime, FadeInSeconds);
		SetRenderOpacity(FadeIn / FadeInSeconds);
	}
	if (RevealedLines < LineWidgets.Num())
	{
		RevealTimer += InDeltaTime;
		while (RevealTimer >= LineRevealInterval && RevealedLines < LineWidgets.Num())
		{
			RevealTimer -= LineRevealInterval;
			if (UWidget* Line = LineWidgets[RevealedLines])
			{
				Line->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			}
			++RevealedLines;
		}
	}
}

void UDAUIDialogueWindow::HandleSlotClicked(UDAUISlotButton* Button)
{
	if (!Button)
	{
		return;
	}
	switch (Button->Group)
	{
	case GroupAccept:
		if (LineQuestIds.IsValidIndex(Button->Index) && LineQuestIds[Button->Index] != 0)
		{
			if (UDAQuestComponent* Quests = FindQuests())
			{
				const int64 QuestId = LineQuestIds[Button->Index];
				PendingAccepts.Add(QuestId);
				Quests->RequestAccept(QuestId);
				Button->SetIsEnabled(false);
			}
		}
		break;
	case GroupTurnIn:
		if (TurnInIds.IsValidIndex(Button->Index))
		{
			if (UDAQuestComponent* Quests = FindQuests())
			{
				Quests->RequestTurnIn(TurnInIds[Button->Index]);
			}
		}
		break;
	case GroupHireTask:
		if (UDAHireComponent* Hire = FindHire(); Hire && Current.Npc.IsValid())
		{
			QuoteTask = static_cast<EDAHireTask>(Button->Index);
			bHaveQuote = false;
			RefreshQuote();
			DAUIBuild::SetFeedback(FeedbackText, LOCTEXT("Asking", "You ask what they would want..."), true);
			FeedbackText->SetColorAndOpacity(FSlateColor(DAUIBuild::DimTextColor()));
			Hire->RequestQuote(Current.Npc, QuoteTask);
		}
		else
		{
			DAUIBuild::SetFeedback(FeedbackText, DAUIQuestLogic::HireResult(EDAHireResult::Disabled), false);
		}
		break;
	case GroupDays:
		HireDays = DAUIQuestLogic::ClampHireDays(HireDays + Button->Index);
		RefreshQuote();
		break;
	case GroupShopBuy:
	case GroupShopSell:
		if (UDAShopComponent* Shop = FindShop(); Shop && bHaveShop && ShopView.Entries.IsValidIndex(Button->Index))
		{
			// One at a time, capped at the price shown: if someone traded first, the server refuses instead of charging more.
			const FDAShopEntry& Entry = ShopView.Entries[Button->Index];
			if (Button->Group == GroupShopBuy)
			{
				Shop->RequestBuy(ShopView.Npc, Entry.ItemId, 1, Entry.SellPrice, FGuid());
			}
			else
			{
				Shop->RequestSell(ShopView.Npc, Entry.ItemId, 1, Entry.BuyPrice, FGuid());
			}
			Button->SetIsEnabled(false);
		}
		break;
	case GroupShopBuyCopy:
	case GroupShopSellCopy:
		if (UDAShopComponent* Shop = FindShop(); Shop && bHaveShop && CopyOffers.IsValidIndex(Button->Index))
		{
			const FCopyOffer& Offer = CopyOffers[Button->Index];
			if (Button->Group == GroupShopBuyCopy)
			{
				Shop->RequestBuy(ShopView.Npc, Offer.ItemId, 1, Offer.Price, Offer.Copy);
			}
			else
			{
				Shop->RequestSell(ShopView.Npc, Offer.ItemId, 1, Offer.Price, Offer.Copy);
			}
			Button->SetIsEnabled(false);
		}
		break;
	case GroupHaggle:
		if (UDAShopComponent* Shop = FindShop(); Shop && bHaveShop)
		{
			bHaggling = true;
			Shop->RequestHaggle(ShopView.Npc);
		}
		break;
	default:
		break;
	}
}

void UDAUIDialogueWindow::HandleConfirmHire()
{
	UDAHireComponent* Hire = FindHire();
	if (!Hire || !bHaveQuote || !Current.Npc.IsValid())
	{
		return;
	}
	Hire->RequestHire(Current.Npc, QuoteTask, DAUIQuestLogic::ClampHireDays(HireDays));
	HireButton->SetIsEnabled(false);
}

void UDAUIDialogueWindow::HandleFarewell()
{
	OnCloseRequested.ExecuteIfBound();
}

void UDAUIDialogueWindow::HandleQuestResult(int64 QuestId, EDAQuestResult Result)
{
	if (PendingAccepts.Remove(QuestId) > 0)
	{
		const int32 Line = LineQuestIds.IndexOfByKey(QuestId);
		if (Result == EDAQuestResult::Ok)
		{
			TakenHere.Add(QuestId);
			DAUIBuild::SetFeedback(FeedbackText, LOCTEXT("Accepted", "You take the work. It is in your quest log (L)."), true);
		}
		else
		{
			DAUIBuild::SetFeedback(FeedbackText, DAUIQuestLogic::QuestResult(Result), false);
		}
		if (AcceptButtons.IsValidIndex(Line) && AcceptButtons[Line])
		{
			AcceptButtons[Line]->SetIsEnabled(Result != EDAQuestResult::Ok);
			AcceptLabels[Line]->SetText(Result == EDAQuestResult::Ok ? LOCTEXT("Taken", "Taken") : LOCTEXT("Accept", "Accept"));
		}
		return;
	}
	if (TurnInIds.Contains(QuestId))
	{
		DAUIBuild::SetFeedback(FeedbackText,
			Result == EDAQuestResult::Ok ? LOCTEXT("Paid", "They take it and pay what was promised.") : DAUIQuestLogic::QuestResult(Result),
			Result == EDAQuestResult::Ok);
	}
}

void UDAUIDialogueWindow::HandleQuestsChanged()
{
	RebuildTurnIns();
}

void UDAUIDialogueWindow::HandleQuote(FDANpcId Npc, int64 DailyWage, EDAHireResult Result)
{
	if (Npc != Current.Npc)
	{
		return;
	}
	if (Result == EDAHireResult::Ok && DailyWage > 0)
	{
		bHaveQuote = true;
		QuotedWage = DailyWage;
		HireButton->SetIsEnabled(true);
		DAUIBuild::SetFeedback(FeedbackText, FText::GetEmpty(), true);
	}
	else
	{
		bHaveQuote = false;
		DAUIBuild::SetFeedback(FeedbackText, DAUIQuestLogic::HireResult(Result), false);
	}
	RefreshQuote();
}

void UDAUIDialogueWindow::HandleHireResult(int64 ContractId, EDAHireResult Result)
{
	if (!bHaveQuote)
	{
		return; // an answer for the hirelings screen (collect, dismiss), not for this window
	}
	HireButton->SetIsEnabled(true);
	if (Result == EDAHireResult::Ok)
	{
		bHaveQuote = false;
		RefreshQuote();
		DAUIBuild::SetFeedback(FeedbackText,
			FText::Format(LOCTEXT("Hired", "{0} agrees and pockets the coin. See your hirelings (H)."), FText::FromString(Current.NpcName)), true);
	}
	else
	{
		DAUIBuild::SetFeedback(FeedbackText, DAUIQuestLogic::HireResult(Result), false);
	}
}

void UDAUIDialogueWindow::HandleShopView(const FDAShopView& Shop)
{
	if (!Current.Npc.IsValid() || Shop.Npc != Current.Npc)
	{
		return;
	}
	ShopView = Shop;
	bHaveShop = true;
	RebuildShop();
}

void UDAUIDialogueWindow::HandleShopResult(FDANpcId Npc, FName ItemId, EDAShopResult Result, int64 Total)
{
	if (Npc == Current.Npc && ItemId.IsNone() && bHaggling)
	{
		bHaggling = false;
		DAUIBuild::SetFeedback(FeedbackText,
			Result == EDAShopResult::Ok ? LOCTEXT("HaggleWon", "They give a little. Better prices, for a while.") : DAUIShopLogic::Result(Result),
			Result == EDAShopResult::Ok);
		return;
	}
	if (Npc != Current.Npc || ItemId.IsNone())
	{
		return; // a refused look at the shop changes nothing here; the server sends a fresh view after each trade
	}
	if (Result == EDAShopResult::Ok)
	{
		const bool bBought = ShopView.Entries.ContainsByPredicate([ItemId](const FDAShopEntry& E) { return E.ItemId == ItemId && (E.ForSale > 0 || !E.CopiesForSale.IsEmpty()); });
		DAUIBuild::SetFeedback(FeedbackText,
			FText::Format(bBought ? LOCTEXT("Bought", "You buy {0} for {1}.") : LOCTEXT("Sold", "You sell {0} for {1}."), ShopItemName(ItemId), DAUIFormat::Coins(Total)),
			true);
	}
	else
	{
		DAUIBuild::SetFeedback(FeedbackText, DAUIShopLogic::Result(Result), false);
	}
}

#undef LOCTEXT_NAMESPACE
