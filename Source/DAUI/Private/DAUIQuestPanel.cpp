// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIQuestPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAQuestComponent.h"
#include "DAUIFormat.h"
#include "DAUIQuestLogic.h"
#include "GameFramework/PlayerState.h"

#define LOCTEXT_NAMESPACE "DAUIQuestPanel"

namespace
{
	FLinearColor StatusColor(EDAQuestStatus Status)
	{
		switch (Status)
		{
		case EDAQuestStatus::ReadyToTurnIn: return DAUIBuild::GoodColor();
		case EDAQuestStatus::Failed:
		case EDAQuestStatus::Expired:       return DAUIBuild::BadColor();
		case EDAQuestStatus::Active:        return DAUIBuild::AccentColor();
		default:                            return DAUIBuild::DimTextColor();
		}
	}
}

FText UDAUIQuestPanel::GetTabTitle() const
{
	return LOCTEXT("Title", "Quests (L)");
}

UDAQuestComponent* UDAUIQuestPanel::FindQuests() const
{
	const APlayerState* PS = GetOwningPlayerState();
	return PS ? PS->FindComponentByClass<UDAQuestComponent>() : nullptr;
}

UWidget* UDAUIQuestPanel::BuildLayout(UWidgetTree& Tree)
{
	UVerticalBox* Outer = Tree.ConstructWidget<UVerticalBox>();
	UHorizontalBox* Split = Tree.ConstructWidget<UHorizontalBox>();
	Outer->AddChildToVerticalBox(Split)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// List.
	UVerticalBox* Left = Tree.ConstructWidget<UVerticalBox>();
	Left->AddChildToVerticalBox(DAUIBuild::BoldText(Tree, LOCTEXT("Log", "Your work"), 16, DAUIBuild::AccentColor()));
	Left->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 6.f));
	UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
	ListBox = Tree.ConstructWidget<UVerticalBox>();
	Scroll->AddChild(ListBox);
	Left->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	EmptyText = DAUIBuild::Text(Tree,
		LOCTEXT("Empty", "You carry no work. Talk to people, or read the job board in a settlement, to find some."), 14, DAUIBuild::DimTextColor());
	EmptyText->SetAutoWrapText(true);
	Left->AddChildToVerticalBox(EmptyText);
	USizeBox* LeftSize = Tree.ConstructWidget<USizeBox>();
	LeftSize->SetWidthOverride(320.f);
	LeftSize->AddChild(Left);
	Split->AddChildToHorizontalBox(LeftSize)->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));

	// Detail.
	UVerticalBox* Right = Tree.ConstructWidget<UVerticalBox>();
	TitleText = DAUIBuild::BoldText(Tree, FText::GetEmpty(), 20, DAUIBuild::AccentColor());
	TitleText->SetAutoWrapText(true);
	Right->AddChildToVerticalBox(TitleText);
	StatusText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
	Right->AddChildToVerticalBox(StatusText)->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
	Right->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 8.f));
	GiverText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14, DAUIBuild::DimTextColor());
	Right->AddChildToVerticalBox(GiverText);
	DescriptionText = DAUIBuild::Text(Tree, FText::GetEmpty(), 15);
	DescriptionText->SetAutoWrapText(true);
	Right->AddChildToVerticalBox(DescriptionText)->SetPadding(FMargin(0.f, 8.f));

	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
	ProgressRow = Row;
	USizeBox* BarSize = Tree.ConstructWidget<USizeBox>();
	BarSize->SetHeightOverride(12.f);
	ProgressBar = Tree.ConstructWidget<UProgressBar>();
	ProgressBar->SetFillColorAndOpacity(DAUIBuild::AccentColor());
	BarSize->AddChild(ProgressBar);
	UHorizontalBoxSlot* BarSlot = Row->AddChildToHorizontalBox(BarSize);
	BarSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	BarSlot->SetVerticalAlignment(VAlign_Center);
	ProgressText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
	Row->AddChildToHorizontalBox(ProgressText)->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	Right->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 4.f));

	RewardText = DAUIBuild::Text(Tree, FText::GetEmpty(), 15, DAUIBuild::AccentColor());
	Right->AddChildToVerticalBox(RewardText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	TimeText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14, DAUIBuild::DimTextColor());
	Right->AddChildToVerticalBox(TimeText);

	Right->AddChildToVerticalBox(Tree.ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UHorizontalBox* Buttons = Tree.ConstructWidget<UHorizontalBox>();
	TurnInButton = DAUIBuild::TextButton(Tree, LOCTEXT("TurnIn", "Turn in"), 15);
	Buttons->AddChildToHorizontalBox(TurnInButton);
	Buttons->AddChildToHorizontalBox(Tree.ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	AbandonButton = Tree.ConstructWidget<UButton>();
	DAUIBuild::SetButtonColor(AbandonButton, DAUIBuild::SlotColor());
	AbandonLabel = DAUIBuild::Text(Tree, LOCTEXT("Abandon", "Abandon"), 15);
	AbandonButton->AddChild(AbandonLabel);
	Buttons->AddChildToHorizontalBox(AbandonButton);
	Right->AddChildToVerticalBox(Buttons);
	DetailBox = Right;
	Split->AddChildToHorizontalBox(Right)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
	FeedbackText->SetAutoWrapText(true);
	Outer->AddChildToVerticalBox(FeedbackText)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	return Outer;
}

void UDAUIQuestPanel::NativeConstruct()
{
	Super::NativeConstruct();
	TurnInButton->OnClicked.AddUniqueDynamic(this, &UDAUIQuestPanel::HandleTurnIn);
	AbandonButton->OnClicked.AddUniqueDynamic(this, &UDAUIQuestPanel::HandleAbandon);
	Bind();
	bDirty = true;
}

void UDAUIQuestPanel::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UDAUIQuestPanel::Bind()
{
	UDAQuestComponent* Quests = FindQuests();
	if (Quests && BoundQuests.Get() != Quests)
	{
		Unbind();
		Quests->OnQuestsChanged.AddUniqueDynamic(this, &UDAUIQuestPanel::HandleQuestsChanged);
		Quests->OnQuestResult.AddUniqueDynamic(this, &UDAUIQuestPanel::HandleQuestResult);
		BoundQuests = Quests;
		bDirty = true;
	}
}

void UDAUIQuestPanel::Unbind()
{
	if (UDAQuestComponent* Quests = BoundQuests.Get())
	{
		Quests->OnQuestsChanged.RemoveDynamic(this, &UDAUIQuestPanel::HandleQuestsChanged);
		Quests->OnQuestResult.RemoveDynamic(this, &UDAUIQuestPanel::HandleQuestResult);
	}
	BoundQuests.Reset();
}

void UDAUIQuestPanel::OnPanelShown()
{
	bShown = true;
	Bind();
	bDirty = true;
	ArmedAbandonId = 0;
	DAUIBuild::SetFeedback(FeedbackText, FText::GetEmpty(), true);
}

void UDAUIQuestPanel::OnPanelHidden()
{
	bShown = false;
	ArmedAbandonId = 0;
}

void UDAUIQuestPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bShown)
	{
		return;
	}
	// The quest component is added at login on the server and can replicate after the window is built.
	if (!BoundQuests.IsValid())
	{
		Bind();
	}
	if (bDirty)
	{
		bDirty = false;
		RedrawList();
		RedrawDetail();
	}
}

void UDAUIQuestPanel::HandleQuestsChanged()
{
	bDirty = true;
}

const FDAQuestView* UDAUIQuestPanel::FindSelected() const
{
	return Sorted.FindByPredicate([this](const FDAQuestView& Q) { return Q.QuestId == SelectedId; });
}

void UDAUIQuestPanel::RedrawList()
{
	UWidgetTree& Tree = *WidgetTree;
	const UDAQuestComponent* Quests = BoundQuests.Get();
	Sorted = Quests ? Quests->GetActiveView() : TArray<FDAQuestView>();
	DAUIQuestLogic::SortLog(Sorted);
	if (!FindSelected())
	{
		SelectedId = Sorted.IsEmpty() ? 0 : Sorted[0].QuestId;
	}

	DAUIBuild::Clear(ListBox);
	RowButtons.Reset();
	for (int32 i = 0; i < Sorted.Num(); ++i)
	{
		const FDAQuestView& Quest = Sorted[i];
		UDAUISlotButton* Row = Tree.ConstructWidget<UDAUISlotButton>();
		Row->Group = 0;
		Row->Index = i;
		DAUIBuild::SetButtonColor(Row, Quest.QuestId == SelectedId ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
		UVerticalBox* Lines = Tree.ConstructWidget<UVerticalBox>();
		UTextBlock* Title = DAUIBuild::Text(Tree, FText::FromString(Quest.Title), 14);
		Title->SetAutoWrapText(true);
		Lines->AddChildToVerticalBox(Title);
		FText Sub = DAUIQuestLogic::QuestStatus(Quest.Status);
		const FText Progress = Quest.Kind == EDAQuestKind::Escort ? DAUIQuestLogic::EscortStep(Quest) : DAUIQuestLogic::Progress(Quest.Progress, Quest.Required);
		if (!Progress.IsEmpty() && Quest.Status == EDAQuestStatus::Active)
		{
			Sub = FText::Format(LOCTEXT("StatusProgress", "{0}  {1}"), Sub, Progress);
		}
		UTextBlock* SubText = DAUIBuild::Text(Tree, Sub, 12, StatusColor(Quest.Status));
		SubText->SetAutoWrapText(true);
		Lines->AddChildToVerticalBox(SubText);
		Row->AddChild(Lines);
		Row->OnSlotClicked.AddDynamic(this, &UDAUIQuestPanel::HandleRowClicked);
		ListBox->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
		RowButtons.Add(Row);
	}
	EmptyText->SetVisibility(Sorted.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UDAUIQuestPanel::RedrawDetail()
{
	const FDAQuestView* Quest = FindSelected();
	DetailBox->SetVisibility(Quest ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Hidden);
	if (!Quest)
	{
		return;
	}
	TitleText->SetText(FText::FromString(Quest->Title));
	StatusText->SetText(DAUIQuestLogic::QuestStatus(Quest->Status));
	StatusText->SetColorAndOpacity(FSlateColor(StatusColor(Quest->Status)));
	const FString Place = Quest->Region.IsNone() ? FString() : Quest->Region.ToString().Replace(TEXT("_"), TEXT(" "));
	GiverText->SetText(Place.IsEmpty()
		? FText::Format(LOCTEXT("Giver", "Asked by {0}"), FText::FromString(Quest->GiverName))
		: FText::Format(LOCTEXT("GiverPlace", "Asked by {0}, {1}"), FText::FromString(Quest->GiverName), FText::FromString(Place)));
	DescriptionText->SetText(FText::FromString(Quest->Description));

	const bool bHasCount = Quest->Required > 0;
	ProgressRow->SetVisibility(bHasCount ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	ProgressBar->SetPercent(DAUIQuestLogic::ProgressFraction(Quest->Progress, Quest->Required, Quest->Status));
	switch (Quest->Kind)
	{
	case EDAQuestKind::Deliver:
		ProgressText->SetText(FText::Format(LOCTEXT("Bring", "bring {0}"), FText::AsNumber(Quest->Required)));
		break;
	case EDAQuestKind::Escort:
		ProgressText->SetText(FText::Format(LOCTEXT("Walked", "{0}% of the way"), FText::AsNumber(Quest->Progress)));
		break;
	default:
		ProgressText->SetText(DAUIQuestLogic::Progress(Quest->Progress, Quest->Required));
		break;
	}

	RewardText->SetText(FText::Format(LOCTEXT("Reward", "Reward: {0}, held by the giver until you finish"), DAUIFormat::Coins(Quest->RewardCoins)));
	TimeText->SetText(Quest->Status == EDAQuestStatus::ReadyToTurnIn
		? LOCTEXT("NoRush", "Finished. The reward waits for you.")
		: FText::Format(LOCTEXT("TimeLeft", "Time left: {0}"), DAUIQuestLogic::TimeLeft(Quest->SimHoursLeft)));

	TurnInButton->SetIsEnabled(DAUIQuestLogic::CanTurnIn(*Quest));
	AbandonButton->SetIsEnabled(DAUIQuestLogic::CanAbandon(*Quest));
	const bool bArmed = ArmedAbandonId == Quest->QuestId;
	AbandonLabel->SetText(!bArmed ? LOCTEXT("Abandon", "Abandon")
		: Quest->AbandonPenalty > 0
			? FText::Format(LOCTEXT("AbandonCost", "Press again to leave them. It costs you {0}"), DAUIFormat::Coins(Quest->AbandonPenalty))
			: LOCTEXT("AbandonConfirm", "Press again to give it up"));
	AbandonLabel->SetColorAndOpacity(FSlateColor(bArmed ? DAUIBuild::BadColor() : DAUIBuild::TextColor()));
}

void UDAUIQuestPanel::HandleRowClicked(UDAUISlotButton* Button)
{
	if (Button && Sorted.IsValidIndex(Button->Index))
	{
		SelectedId = Sorted[Button->Index].QuestId;
		ArmedAbandonId = 0;
		for (int32 i = 0; i < RowButtons.Num(); ++i)
		{
			DAUIBuild::SetButtonColor(RowButtons[i], i == Button->Index ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
		}
		RedrawDetail();
	}
}

void UDAUIQuestPanel::HandleTurnIn()
{
	if (UDAQuestComponent* Quests = BoundQuests.Get(); Quests && SelectedId != 0)
	{
		Quests->RequestTurnIn(SelectedId);
	}
}

void UDAUIQuestPanel::HandleAbandon()
{
	UDAQuestComponent* Quests = BoundQuests.Get();
	if (!Quests || SelectedId == 0)
	{
		return;
	}
	if (ArmedAbandonId != SelectedId)
	{
		ArmedAbandonId = SelectedId;
		RedrawDetail();
		return;
	}
	ArmedAbandonId = 0;
	Quests->RequestAbandon(SelectedId);
	RedrawDetail();
}

void UDAUIQuestPanel::HandleQuestResult(int64 QuestId, EDAQuestResult Result)
{
	if (!bShown)
	{
		return;
	}
	const FDAQuestView* Quest = Sorted.FindByPredicate([QuestId](const FDAQuestView& Q) { return Q.QuestId == QuestId; });
	if (!Quest)
	{
		// Accept results from the job board or a conversation: those screens say it themselves.
		return;
	}
	if (Result == EDAQuestResult::Ok)
	{
		DAUIBuild::SetFeedback(FeedbackText, FText::Format(LOCTEXT("Done", "{0}: done."), FText::FromString(Quest->Title)), true);
	}
	else
	{
		DAUIBuild::SetFeedback(FeedbackText, DAUIQuestLogic::QuestResult(Result), DAUIQuestLogic::IsGoodResult(Result));
	}
	bDirty = true;
}

#undef LOCTEXT_NAMESPACE
