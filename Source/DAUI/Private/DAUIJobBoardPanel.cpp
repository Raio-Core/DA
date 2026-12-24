// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIJobBoardPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAQuestComponent.h"
#include "DAUIFormat.h"
#include "DAUIQuestLogic.h"
#include "GameFramework/PlayerState.h"
#include "World/DAWorldNames.h"

#define LOCTEXT_NAMESPACE "DAUIJobBoardPanel"

FText UDAUIJobBoardPanel::GetTabTitle() const
{
	return LOCTEXT("Title", "Job board");
}

UDAQuestComponent* UDAUIJobBoardPanel::FindQuests() const
{
	const APlayerState* PS = GetOwningPlayerState();
	return PS ? PS->FindComponentByClass<UDAQuestComponent>() : nullptr;
}

UWidget* UDAUIJobBoardPanel::BuildLayout(UWidgetTree& Tree)
{
	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();

	UHorizontalBox* Header = Tree.ConstructWidget<UHorizontalBox>();
	HeaderText = DAUIBuild::BoldText(Tree, FText::GetEmpty(), 18, DAUIBuild::AccentColor());
	Header->AddChildToHorizontalBox(HeaderText)->SetVerticalAlignment(VAlign_Center);
	Header->AddChildToHorizontalBox(Tree.ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	RefreshButton = DAUIBuild::TextButton(Tree, LOCTEXT("Refresh", "Read again"), 13);
	Header->AddChildToHorizontalBox(RefreshButton);
	Column->AddChildToVerticalBox(Header);
	Column->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 8.f));

	UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
	ListBox = Tree.ConstructWidget<UVerticalBox>();
	Scroll->AddChild(ListBox);
	Column->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
	FeedbackText->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(FeedbackText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	UTextBlock* Note = DAUIBuild::Text(Tree,
		LOCTEXT("Note", "Rewards come out of the asker's own purse and are set aside when you accept, so they are paid even if the asker comes to harm."),
		12, DAUIBuild::DimTextColor());
	Note->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(Note)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	return Column;
}

void UDAUIJobBoardPanel::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshButton->OnClicked.AddUniqueDynamic(this, &UDAUIJobBoardPanel::HandleRefresh);
	Bind();
	bDirty = true;
}

void UDAUIJobBoardPanel::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UDAUIJobBoardPanel::Bind()
{
	UDAQuestComponent* Quests = FindQuests();
	if (Quests && BoundQuests.Get() != Quests)
	{
		Unbind();
		Quests->OnQuestResult.AddUniqueDynamic(this, &UDAUIJobBoardPanel::HandleQuestResult);
		BoundQuests = Quests;
	}
}

void UDAUIJobBoardPanel::Unbind()
{
	if (UDAQuestComponent* Quests = BoundQuests.Get())
	{
		Quests->OnQuestResult.RemoveDynamic(this, &UDAUIJobBoardPanel::HandleQuestResult);
	}
	BoundQuests.Reset();
}

void UDAUIJobBoardPanel::OnPanelShown()
{
	bShown = true;
	Bind();
	bDirty = true;
}

void UDAUIJobBoardPanel::OnPanelHidden()
{
	bShown = false;
}

void UDAUIJobBoardPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!BoundQuests.IsValid())
	{
		Bind();
	}
	if (bShown && bDirty)
	{
		bDirty = false;
		Redraw();
	}
}

void UDAUIJobBoardPanel::ReceiveBoard(FName Region, const TArray<FDAQuestView>& InOffers)
{
	if (Region != BoardRegion)
	{
		Taken.Reset();
	}
	BoardRegion = Region;
	Offers = InOffers;
	Offers.StableSort([](const FDAQuestView& A, const FDAQuestView& B) { return A.RewardCoins > B.RewardCoins; });
	bHaveBoard = true;
	Pending.Reset();
	DAUIBuild::SetFeedback(FeedbackText, FText::GetEmpty(), true);
	bDirty = true;
}

void UDAUIJobBoardPanel::Redraw()
{
	UWidgetTree& Tree = *WidgetTree;
	// "the Great Marsh" from World.json, the name the chronicle and dialogue use, never the raw region ID.
	const FString Place = FDAWorldNames::Get().RegionName(BoardRegion);
	HeaderText->SetText(!bHaveBoard ? LOCTEXT("NoBoard", "Job board")
		: Place.IsEmpty() ? LOCTEXT("BoardHere", "Work wanted here")
		: FText::Format(LOCTEXT("BoardIn", "Work wanted in {0}"), FText::FromString(Place)));
	RefreshButton->SetIsEnabled(bHaveBoard);

	DAUIBuild::Clear(ListBox);
	if (!bHaveBoard)
	{
		UTextBlock* Hint = DAUIBuild::Text(Tree, LOCTEXT("Hint", "Walk up to a job board in a settlement and press the interact key to read it."), 15, DAUIBuild::DimTextColor());
		Hint->SetAutoWrapText(true);
		ListBox->AddChildToVerticalBox(Hint);
		return;
	}
	if (Offers.IsEmpty())
	{
		ListBox->AddChildToVerticalBox(DAUIBuild::Text(Tree, LOCTEXT("Nothing", "Nothing is pinned up today. Come back later."), 15, DAUIBuild::DimTextColor()));
		return;
	}

	for (int32 i = 0; i < Offers.Num(); ++i)
	{
		const FDAQuestView& Offer = Offers[i];
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();

		UVerticalBox* Words = Tree.ConstructWidget<UVerticalBox>();
		Words->AddChildToVerticalBox(DAUIBuild::BoldText(Tree, FText::FromString(Offer.Title), 15));
		Words->AddChildToVerticalBox(DAUIBuild::Text(Tree,
			FText::Format(LOCTEXT("Who", "{0}  -  {1} left"), FText::FromString(Offer.GiverName), DAUIQuestLogic::TimeLeft(Offer.SimHoursLeft)),
			12, DAUIBuild::DimTextColor()));
		UTextBlock* Description = DAUIBuild::Text(Tree, FText::FromString(Offer.Description), 13);
		Description->SetAutoWrapText(true);
		Words->AddChildToVerticalBox(Description)->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
		Row->AddChildToHorizontalBox(Words)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		UVerticalBox* Side = Tree.ConstructWidget<UVerticalBox>();
		UTextBlock* Reward = DAUIBuild::BoldText(Tree, DAUIFormat::Coins(Offer.RewardCoins), 16, DAUIBuild::AccentColor());
		Reward->SetJustification(ETextJustify::Right);
		Side->AddChildToVerticalBox(Reward)->SetHorizontalAlignment(HAlign_Right);

		const bool bTaken = Taken.Contains(Offer.QuestId);
		const bool bPending = Pending.Contains(Offer.QuestId);
		UTextBlock* Label = nullptr;
		UDAUISlotButton* Accept = DAUIBuild::SlotButton(Tree, 0, i, Label, 100.f, 30.f);
		Label->SetJustification(ETextJustify::Center);
		Label->SetText(bTaken ? LOCTEXT("Taken", "Taken") : bPending ? LOCTEXT("Asking", "...") : LOCTEXT("Accept", "Accept"));
		Accept->SetIsEnabled(!bTaken && !bPending);
		Accept->OnSlotClicked.AddDynamic(this, &UDAUIJobBoardPanel::HandleAcceptClicked);
		Side->AddChildToVerticalBox(Accept)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		Row->AddChildToHorizontalBox(Side)->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));

		ListBox->AddChildToVerticalBox(DAUIBuild::Inset(Tree, Row, FMargin(10.f, 8.f)))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}
}

void UDAUIJobBoardPanel::HandleAcceptClicked(UDAUISlotButton* Button)
{
	UDAQuestComponent* Quests = BoundQuests.Get();
	if (!Quests || !Button || !Offers.IsValidIndex(Button->Index))
	{
		return;
	}
	const int64 QuestId = Offers[Button->Index].QuestId;
	Pending.Add(QuestId);
	Quests->RequestAccept(QuestId);
	bDirty = true;
}

void UDAUIJobBoardPanel::HandleQuestResult(int64 QuestId, EDAQuestResult Result)
{
	if (Pending.Remove(QuestId) == 0)
	{
		return;
	}
	const FDAQuestView* Offer = Offers.FindByPredicate([QuestId](const FDAQuestView& Q) { return Q.QuestId == QuestId; });
	if (Result == EDAQuestResult::Ok)
	{
		Taken.Add(QuestId);
		DAUIBuild::SetFeedback(FeedbackText, FText::Format(LOCTEXT("Accepted", "Taken: {0}. It is in your quest log (L)."),
			Offer ? FText::FromString(Offer->Title) : FText::GetEmpty()), true);
	}
	else
	{
		DAUIBuild::SetFeedback(FeedbackText, DAUIQuestLogic::QuestResult(Result), false);
	}
	bDirty = true;
}

void UDAUIJobBoardPanel::HandleRefresh()
{
	if (UDAQuestComponent* Quests = BoundQuests.Get(); Quests && bHaveBoard)
	{
		Quests->RequestBoard(BoardRegion);
	}
}

#undef LOCTEXT_NAMESPACE
