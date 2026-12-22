// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIHirePanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAUIFormat.h"
#include "DAUIQuestLogic.h"
#include "GameFramework/PlayerState.h"
#include "Hire/DAHireComponent.h"

#define LOCTEXT_NAMESPACE "DAUIHirePanel"

FText UDAUIHirePanel::GetTabTitle() const
{
	return LOCTEXT("Title", "Hirelings (H)");
}

UDAHireComponent* UDAUIHirePanel::FindHire() const
{
	const APlayerState* PS = GetOwningPlayerState();
	return PS ? PS->FindComponentByClass<UDAHireComponent>() : nullptr;
}

UWidget* UDAUIHirePanel::BuildLayout(UWidgetTree& Tree)
{
	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
	Column->AddChildToVerticalBox(DAUIBuild::BoldText(Tree, LOCTEXT("Header", "Folk in your pay"), 18, DAUIBuild::AccentColor()));
	SummaryText = DAUIBuild::Text(Tree, FText::GetEmpty(), 13, DAUIBuild::DimTextColor());
	Column->AddChildToVerticalBox(SummaryText)->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
	Column->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 8.f));

	UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
	ListBox = Tree.ConstructWidget<UVerticalBox>();
	Scroll->AddChild(ListBox);
	Column->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
	FeedbackText->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(FeedbackText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	UTextBlock* Note = DAUIBuild::Text(Tree,
		LOCTEXT("Note", "To hire someone, talk to them and ask their wage. Labourers fell and quarry each day; guards fight at your side in battles. Wages are paid up front and not refunded."),
		12, DAUIBuild::DimTextColor());
	Note->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(Note)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	return Column;
}

void UDAUIHirePanel::NativeConstruct()
{
	Super::NativeConstruct();
	Bind();
	bDirty = true;
}

void UDAUIHirePanel::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UDAUIHirePanel::Bind()
{
	UDAHireComponent* Hire = FindHire();
	if (Hire && BoundHire.Get() != Hire)
	{
		Unbind();
		Hire->OnHirelingsChanged.AddUniqueDynamic(this, &UDAUIHirePanel::HandleChanged);
		Hire->OnHireResult.AddUniqueDynamic(this, &UDAUIHirePanel::HandleResult);
		BoundHire = Hire;
		bDirty = true;
	}
}

void UDAUIHirePanel::Unbind()
{
	if (UDAHireComponent* Hire = BoundHire.Get())
	{
		Hire->OnHirelingsChanged.RemoveDynamic(this, &UDAUIHirePanel::HandleChanged);
		Hire->OnHireResult.RemoveDynamic(this, &UDAUIHirePanel::HandleResult);
	}
	BoundHire.Reset();
}

void UDAUIHirePanel::OnPanelShown()
{
	bShown = true;
	ArmedDismissId = 0;
	Bind();
	bDirty = true;
	DAUIBuild::SetFeedback(FeedbackText, FText::GetEmpty(), true);
}

void UDAUIHirePanel::OnPanelHidden()
{
	bShown = false;
	ArmedDismissId = 0;
}

void UDAUIHirePanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bShown)
	{
		return;
	}
	if (!BoundHire.IsValid())
	{
		Bind();
	}
	if (bDirty)
	{
		bDirty = false;
		Redraw();
	}
}

void UDAUIHirePanel::HandleChanged()
{
	bDirty = true;
}

void UDAUIHirePanel::Redraw()
{
	UWidgetTree& Tree = *WidgetTree;
	const UDAHireComponent* Hire = BoundHire.Get();
	Shown = Hire ? Hire->GetHirelings() : TArray<FDAHireView>();

	int64 DailyTotal = 0;
	for (const FDAHireView& View : Shown)
	{
		DailyTotal += FMath::Max<int64>(0, View.DailyWage);
	}
	SummaryText->SetText(Shown.IsEmpty()
		? LOCTEXT("None", "No one works for you.")
		: FText::Format(LOCTEXT("Summary", "{0} {0}|plural(one=hireling,other=hirelings), {1} a day in wages"), Shown.Num(), DAUIFormat::Coins(DailyTotal)));

	DAUIBuild::Clear(ListBox);
	for (int32 i = 0; i < Shown.Num(); ++i)
	{
		const FDAHireView& View = Shown[i];
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();

		UVerticalBox* Words = Tree.ConstructWidget<UVerticalBox>();
		Words->AddChildToVerticalBox(DAUIBuild::BoldText(Tree, View.NpcTitle.IsEmpty() ? LOCTEXT("Someone", "A hireling") : View.NpcTitle, 15));
		Words->AddChildToVerticalBox(DAUIBuild::Text(Tree,
			FText::Format(LOCTEXT("Terms", "{0}  -  {1} a day  -  {2} left"), DAUIQuestLogic::HireTask(View.Task), DAUIFormat::Coins(View.DailyWage),
				DAUIQuestLogic::TimeLeft(View.HoursLeft)),
			13, DAUIBuild::DimTextColor()));
		if (View.Task == EDAHireTask::Labour)
		{
			Words->AddChildToVerticalBox(DAUIBuild::Text(Tree,
				View.OwedItemCount > 0
					? FText::Format(LOCTEXT("Owed", "{0} {0}|plural(one=load,other=loads) of goods waiting for you"), View.OwedItemCount)
					: LOCTEXT("NothingYet", "Nothing piled up yet"),
				13, View.OwedItemCount > 0 ? DAUIBuild::AccentColor() : DAUIBuild::DimTextColor()));
		}
		Row->AddChildToHorizontalBox(Words)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		if (View.Task == EDAHireTask::Labour)
		{
			UTextBlock* Label = nullptr;
			UDAUISlotButton* Collect = DAUIBuild::SlotButton(Tree, GroupCollect, i, Label, 96.f, 30.f);
			Label->SetText(LOCTEXT("Collect", "Collect"));
			Label->SetJustification(ETextJustify::Center);
			Collect->SetIsEnabled(View.OwedItemCount > 0);
			Collect->OnSlotClicked.AddDynamic(this, &UDAUIHirePanel::HandleButton);
			UHorizontalBoxSlot* CollectSlot = Row->AddChildToHorizontalBox(Collect);
			CollectSlot->SetVerticalAlignment(VAlign_Center);
			CollectSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		}

		const bool bArmed = ArmedDismissId == View.ContractId;
		UTextBlock* DismissLabel = nullptr;
		UDAUISlotButton* Dismiss = DAUIBuild::SlotButton(Tree, GroupDismiss, i, DismissLabel, bArmed ? 150.f : 96.f, 30.f);
		DismissLabel->SetText(bArmed ? LOCTEXT("DismissConfirm", "Press again to let go") : LOCTEXT("Dismiss", "Dismiss"));
		DismissLabel->SetJustification(ETextJustify::Center);
		if (bArmed)
		{
			DismissLabel->SetColorAndOpacity(FSlateColor(DAUIBuild::BadColor()));
		}
		Dismiss->OnSlotClicked.AddDynamic(this, &UDAUIHirePanel::HandleButton);
		UHorizontalBoxSlot* DismissSlot = Row->AddChildToHorizontalBox(Dismiss);
		DismissSlot->SetVerticalAlignment(VAlign_Center);
		DismissSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));

		ListBox->AddChildToVerticalBox(DAUIBuild::Inset(Tree, Row, FMargin(10.f, 8.f)))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}
}

void UDAUIHirePanel::HandleButton(UDAUISlotButton* Button)
{
	UDAHireComponent* Hire = BoundHire.Get();
	if (!Hire || !Button || !Shown.IsValidIndex(Button->Index))
	{
		return;
	}
	const int64 ContractId = Shown[Button->Index].ContractId;
	if (Button->Group == GroupCollect)
	{
		Hire->RequestCollect(ContractId);
	}
	else if (Button->Group == GroupDismiss)
	{
		if (ArmedDismissId != ContractId)
		{
			ArmedDismissId = ContractId;
		}
		else
		{
			ArmedDismissId = 0;
			Hire->RequestDismiss(ContractId);
		}
		bDirty = true;
	}
}

void UDAUIHirePanel::HandleResult(int64 ContractId, EDAHireResult Result)
{
	if (!bShown)
	{
		return;
	}
	DAUIBuild::SetFeedback(FeedbackText, Result == EDAHireResult::Ok ? LOCTEXT("Ok", "Done.") : DAUIQuestLogic::HireResult(Result), Result == EDAHireResult::Ok);
	bDirty = true;
}

#undef LOCTEXT_NAMESPACE
