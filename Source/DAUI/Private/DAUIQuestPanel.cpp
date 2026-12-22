// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIQuestPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAPlayerState.h"
#include "DAQuestComponent.h"
#include "DAUIQuestLogic.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "DAUIQuestPanel"

FText UDAUIQuestPanel::GetTabTitle() const
{
	return LOCTEXT("TabTitle", "Quests");
}

UWidget* UDAUIQuestPanel::BuildLayout(UWidgetTree& Tree)
{
	UHorizontalBox* Root = Tree.ConstructWidget<UHorizontalBox>();

	// Left: scrollable quest list.
	UVerticalBox* LeftCol = Tree.ConstructWidget<UVerticalBox>();
	Root->AddChildToHorizontalBox(LeftCol)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	LeftCol->AddChildToVerticalBox(DAUIBuild::BoldText(Tree, LOCTEXT("ActiveQuests", "Quest Log"), 16, DAUIBuild::AccentColor()));
	LeftCol->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 4.f, 0.f, 8.f));

	UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
	QuestList = Tree.ConstructWidget<UVerticalBox>();
	Scroll->AddChild(QuestList);
	LeftCol->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Right: selected quest details and actions.
	UVerticalBox* RightCol = Tree.ConstructWidget<UVerticalBox>();
	UHorizontalBoxSlot* RightSlot = Root->AddChildToHorizontalBox(RightCol);
	RightSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	RightSlot->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));

	SelectedTitleText = DAUIBuild::BoldText(Tree, LOCTEXT("NoSelection", "Select a quest"), 16, DAUIBuild::AccentColor());
	RightCol->AddChildToVerticalBox(SelectedTitleText);
	RightCol->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 4.f, 0.f, 8.f));

	SelectedDetailText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
	SelectedDetailText->SetAutoWrapText(true);
	RightCol->AddChildToVerticalBox(SelectedDetailText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UHorizontalBox* Actions = Tree.ConstructWidget<UHorizontalBox>();
	RightCol->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0.f, 8.f, 0.f, 4.f));

	TurnInButton = DAUIBuild::TextButton(Tree, LOCTEXT("TurnIn", "Turn In"), 14);
	TurnInButton->OnClicked.AddDynamic(this, &UDAUIQuestPanel::HandleTurnInClicked);
	Actions->AddChildToHorizontalBox(TurnInButton)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));

	AbandonButton = DAUIBuild::TextButton(Tree, LOCTEXT("Abandon", "Abandon"), 14);
	AbandonButton->OnClicked.AddDynamic(this, &UDAUIQuestPanel::HandleAbandonClicked);
	Actions->AddChildToHorizontalBox(AbandonButton);

	FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 13);
	RightCol->AddChildToVerticalBox(FeedbackText);

	return Root;
}

void UDAUIQuestPanel::NativeConstruct()
{
	Super::NativeConstruct();
	Bind();
	RedrawList();
}

void UDAUIQuestPanel::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UDAUIQuestPanel::OnPanelShown()
{
	Bind();
	RedrawList();
}

void UDAUIQuestPanel::OnPanelHidden()
{
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::GetEmpty());
	}
}

UDAQuestComponent* UDAUIQuestPanel::GetQuestComponent() const
{
	if (ADAPlayerState* PS = GetDAPlayerState())
	{
		if (UDAQuestComponent* Comp = PS->FindComponentByClass<UDAQuestComponent>())
		{
			return Comp;
		}
	}
	if (const APlayerController* PC = GetOwningPlayer())
	{
		return PC->FindComponentByClass<UDAQuestComponent>();
	}
	return nullptr;
}

void UDAUIQuestPanel::Bind()
{
	if (bBound)
	{
		return;
	}
	if (UDAQuestComponent* Quests = GetQuestComponent())
	{
		Quests->OnQuestsChanged.AddDynamic(this, &UDAUIQuestPanel::HandleQuestsChanged);
		Quests->OnQuestResult.AddDynamic(this, &UDAUIQuestPanel::HandleQuestResult);
		bBound = true;
	}
}

void UDAUIQuestPanel::Unbind()
{
	if (!bBound)
	{
		return;
	}
	if (UDAQuestComponent* Quests = GetQuestComponent())
	{
		Quests->OnQuestsChanged.RemoveDynamic(this, &UDAUIQuestPanel::HandleQuestsChanged);
		Quests->OnQuestResult.RemoveDynamic(this, &UDAUIQuestPanel::HandleQuestResult);
	}
	bBound = false;
}

void UDAUIQuestPanel::HandleQuestsChanged()
{
	RedrawList();
}

void UDAUIQuestPanel::HandleQuestResult(int64 QuestId, EDAQuestResult Result)
{
	if (FeedbackText)
	{
		const bool bGood = Result == EDAQuestResult::Ok;
		DAUIBuild::SetFeedback(FeedbackText, DAUIQuestLogic::QuestResult(Result), bGood);
	}
	RedrawList();
}

void UDAUIQuestPanel::HandleRowClicked(UDAUISlotButton* Button)
{
	if (Button && CachedQuests.IsValidIndex(Button->Index))
	{
		SelectedQuestId = CachedQuests[Button->Index].QuestId;
		RefreshSelection();
	}
}

void UDAUIQuestPanel::HandleTurnInClicked()
{
	if (UDAQuestComponent* Quests = GetQuestComponent(); Quests && SelectedQuestId > 0)
	{
		Quests->RequestTurnIn(SelectedQuestId);
	}
}

void UDAUIQuestPanel::HandleAbandonClicked()
{
	if (UDAQuestComponent* Quests = GetQuestComponent(); Quests && SelectedQuestId > 0)
	{
		Quests->RequestAbandon(SelectedQuestId);
	}
}

void UDAUIQuestPanel::RedrawList()
{
	if (!QuestList || !WidgetTree)
	{
		return;
	}
	DAUIBuild::Clear(QuestList);
	CachedQuests.Reset();

	if (const UDAQuestComponent* Quests = GetQuestComponent())
	{
		CachedQuests = Quests->GetActiveView();
		DAUIQuestLogic::SortLog(CachedQuests);
	}

	if (CachedQuests.IsEmpty())
	{
		QuestList->AddChildToVerticalBox(DAUIBuild::Text(*WidgetTree, LOCTEXT("EmptyLog", "No active quests."), 14, DAUIBuild::DimTextColor()));
		SelectedQuestId = 0;
		RefreshSelection();
		return;
	}

	for (int32 i = 0; i < CachedQuests.Num(); ++i)
	{
		const FDAQuestView& Q = CachedQuests[i];
		UTextBlock* Label = nullptr;
		const FText RowText = FText::Format(
			LOCTEXT("QuestRow", "{0}  [{1}]  {2}"),
			FText::FromString(Q.Title),
			DAUIQuestLogic::QuestStatus(Q.Status),
			DAUIQuestLogic::Progress(Q.Progress, Q.Required));
		UDAUISlotButton* Btn = DAUIBuild::SlotButton(*WidgetTree, 0, i, Label, 360.f, 44.f);
		Label->SetText(RowText);
		Btn->OnSlotClicked.AddDynamic(this, &UDAUIQuestPanel::HandleRowClicked);
		DAUIBuild::SetButtonColor(Btn, Q.QuestId == SelectedQuestId ? DAUIBuild::SelectedColor() : DAUIBuild::RowColor());
		QuestList->AddChildToVerticalBox(Btn)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	}
	RefreshSelection();
}

void UDAUIQuestPanel::RefreshSelection()
{
	const FDAQuestView* Found = CachedQuests.FindByPredicate([this](const FDAQuestView& Item) { return Item.QuestId == SelectedQuestId; });
	if (!Found && !CachedQuests.IsEmpty())
	{
		Found = &CachedQuests[0];
		SelectedQuestId = Found->QuestId;
	}

	if (!Found)
	{
		SelectedTitleText->SetText(LOCTEXT("NoSelection", "Select a quest"));
		SelectedDetailText->SetText(FText::GetEmpty());
		TurnInButton->SetIsEnabled(false);
		AbandonButton->SetIsEnabled(false);
		return;
	}

	SelectedTitleText->SetText(FText::FromString(Found->Title));
	const FText Details = FText::Format(
		LOCTEXT("QuestDetails", "{0}\n\nGiver: {1}\nStatus: {2}\nProgress: {3}\nTime Remaining: {4}\nReward: {5} coin"),
		FText::FromString(Found->Description),
		FText::FromString(Found->GiverName),
		DAUIQuestLogic::QuestStatus(Found->Status),
		DAUIQuestLogic::Progress(Found->Progress, Found->Required),
		DAUIQuestLogic::TimeLeft(Found->SimHoursLeft),
		FText::AsNumber(Found->RewardCoins));
	SelectedDetailText->SetText(Details);
	TurnInButton->SetIsEnabled(DAUIQuestLogic::CanTurnIn(*Found));
	AbandonButton->SetIsEnabled(DAUIQuestLogic::CanAbandon(*Found));
}

#undef LOCTEXT_NAMESPACE
