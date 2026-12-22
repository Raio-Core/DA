// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loop/DAUILoopFeed.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAUIWidgets.h"

namespace DAUILoopFeedPrivate
{
	constexpr int32 MaxLines = 7;
	constexpr float LineSeconds = 5.f;
	constexpr float FadeSeconds = 1.f;
}

TSharedRef<SWidget> UDAUILoopFeed::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UWidgetTree& Tree = *WidgetTree;
		UCanvasPanel* Canvas = Tree.ConstructWidget<UCanvasPanel>();

		// Feed: right edge, a little below the middle (clear of the compass, map corner and vitals).
		LineBox = Tree.ConstructWidget<UVerticalBox>();
		UCanvasPanelSlot* LineSlot = Canvas->AddChildToCanvas(LineBox);
		LineSlot->SetAnchors(FAnchors(1.f, 0.55f, 1.f, 0.55f));
		LineSlot->SetAlignment(FVector2D(1.f, 0.f));
		LineSlot->SetPosition(FVector2D(-24.f, 0.f));
		LineSlot->SetAutoSize(true);

		// Craft bar: under the interaction prompt.
		UVerticalBox* Craft = Tree.ConstructWidget<UVerticalBox>();
		CraftText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14, DAUIBuild::AccentColor());
		CraftText->SetJustification(ETextJustify::Center);
		Craft->AddChildToVerticalBox(CraftText);
		USizeBox* BarSize = Tree.ConstructWidget<USizeBox>();
		BarSize->SetWidthOverride(260.f);
		BarSize->SetHeightOverride(10.f);
		CraftBar = Tree.ConstructWidget<UProgressBar>();
		CraftBar->SetFillColorAndOpacity(DAUIBuild::AccentColor());
		BarSize->AddChild(CraftBar);
		Craft->AddChildToVerticalBox(BarSize);
		UCanvasPanelSlot* CraftSlot = Canvas->AddChildToCanvas(Craft);
		CraftSlot->SetAnchors(FAnchors(0.5f, 0.68f, 0.5f, 0.68f));
		CraftSlot->SetAlignment(FVector2D(0.5f, 0.f));
		CraftSlot->SetAutoSize(true);
		CraftBox = Craft;
		CraftBox->SetVisibility(ESlateVisibility::Collapsed);

		WidgetTree->RootWidget = Canvas;
	}
	return Super::RebuildWidget();
}

void UDAUILoopFeed::AddLine(const FText& Text, const FLinearColor& Color)
{
	if (!LineBox || Text.IsEmpty())
	{
		return;
	}
	UTextBlock* Block = DAUIBuild::Text(*WidgetTree, Text, 16, Color);
	Block->SetJustification(ETextJustify::Right);
	Block->SetShadowOffset(FVector2D(1.f, 1.f));
	Block->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	LineBox->AddChildToVerticalBox(Block)->SetHorizontalAlignment(HAlign_Right);
	Lines.Add({Block, 0.f});
	while (Lines.Num() > DAUILoopFeedPrivate::MaxLines)
	{
		LineBox->RemoveChild(Lines[0].Text);
		Lines.RemoveAt(0);
	}
}

void UDAUILoopFeed::StartCraft(const FText& Name, float Seconds)
{
	CraftSeconds = Seconds;
	CraftElapsed = 0.f;
	if (!CraftBox || Seconds <= 0.f)
	{
		StopCraft();
		return;
	}
	CraftText->SetText(Name);
	CraftBar->SetPercent(0.f);
	CraftBox->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UDAUILoopFeed::StopCraft()
{
	CraftSeconds = 0.f;
	if (CraftBox)
	{
		CraftBox->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UDAUILoopFeed::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	using namespace DAUILoopFeedPrivate;
	for (int32 Index = Lines.Num() - 1; Index >= 0; --Index)
	{
		FLine& Line = Lines[Index];
		Line.Age += InDeltaTime;
		if (Line.Age >= LineSeconds)
		{
			LineBox->RemoveChild(Line.Text);
			Lines.RemoveAt(Index);
			continue;
		}
		const float Fade = FMath::Clamp((LineSeconds - Line.Age) / FadeSeconds, 0.f, 1.f);
		Line.Text->SetRenderOpacity(Fade);
	}
	if (CraftSeconds > 0.f && CraftBar)
	{
		CraftElapsed += InDeltaTime;
		CraftBar->SetPercent(FMath::Clamp(CraftElapsed / CraftSeconds, 0.f, 1.f));
	}
}
