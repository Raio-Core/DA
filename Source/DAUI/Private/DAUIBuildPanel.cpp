// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIBuildPanel.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAUIWidgets.h"

TSharedRef<SWidget> UDAUIBuildPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
		const auto AddRow = [Rows](UTextBlock* Block)
		{
			Block->SetJustification(ETextJustify::Center);
			Rows->AddChildToVerticalBox(Block)->SetPadding(FMargin(0.f, 1.f));
			return Block;
		};
		TitleText = AddRow(DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 17, DAUIBuild::AccentColor()));
		CostText = AddRow(DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 14));
		ProblemText = AddRow(DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 14, DAUIBuild::BadColor()));
		PlotText = AddRow(DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 12, DAUIBuild::DimTextColor()));
		KeysText = AddRow(DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 12, DAUIBuild::DimTextColor()));

		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>();
		DAUIBuild::StyleWindow(Frame);
		Frame->SetPadding(FMargin(18.f, 10.f));
		Frame->AddChild(Rows);
		UCanvasPanelSlot* FrameSlot = Canvas->AddChildToCanvas(Frame);
		FrameSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
		FrameSlot->SetAlignment(FVector2D(0.5f, 1.f));
		FrameSlot->SetPosition(FVector2D(0.f, -24.f));
		FrameSlot->SetAutoSize(true);
		WidgetTree->RootWidget = Canvas;
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void UDAUIBuildPanel::SetLines(const FDAUIBuildLines& Lines)
{
	const auto Set = [](UTextBlock* Block, const FText& Line)
	{
		if (Block)
		{
			Block->SetText(Line);
			Block->SetVisibility(Line.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}
	};
	Set(TitleText, Lines.Title);
	Set(CostText, Lines.Cost);
	Set(ProblemText, Lines.Problem);
	Set(PlotText, Lines.Plot);
	Set(KeysText, Lines.Keys);
	if (CostText)
	{
		CostText->SetColorAndOpacity(FSlateColor(Lines.bCanPay ? DAUIBuild::TextColor() : DAUIBuild::BadColor()));
	}
}
