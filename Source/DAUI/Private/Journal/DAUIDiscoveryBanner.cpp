// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Journal/DAUIDiscoveryBanner.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAUIWidgets.h"
#include "Journal/DAUIJournalSettings.h"

namespace DAUIDiscoveryBannerPrivate
{
	constexpr float FadeSeconds = 0.4f;
	/** Long texts stay up longer: this many letters are read in a second. */
	constexpr float LettersPerSecond = 22.f;
	constexpr float MaxSeconds = 14.f;
	/** Finding, studying and finishing a collection can all come at once; beyond this the journal has the rest. */
	constexpr int32 MaxQueued = 6;
}

TSharedRef<SWidget> UDAUIDiscoveryBanner::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UWidgetTree& Tree = *WidgetTree;
		UCanvasPanel* Canvas = Tree.ConstructWidget<UCanvasPanel>();
		Frame = Tree.ConstructWidget<UBorder>();
		DAUIBuild::StyleWindow(Frame);
		Frame->SetPadding(FMargin(20.f, 12.f));
		UCanvasPanelSlot* FrameSlot = Canvas->AddChildToCanvas(Frame);
		FrameSlot->SetAnchors(FAnchors(0.5f, 0.14f, 0.5f, 0.14f));
		FrameSlot->SetAlignment(FVector2D(0.5, 0.0));
		FrameSlot->SetAutoSize(true);

		USizeBox* Size = Tree.ConstructWidget<USizeBox>();
		Size->SetWidthOverride(560.f);
		Frame->SetContent(Size);
		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
		Size->AddChild(Column);

		TitleText = DAUIBuild::BoldText(Tree, FText::GetEmpty(), 22, DAUIBuild::AccentColor());
		TitleText->SetJustification(ETextJustify::Center);
		TitleText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(TitleText);
		Column->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 6.f));
		BodyText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
		BodyText->SetJustification(ETextJustify::Center);
		BodyText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(BodyText);

		Frame->SetVisibility(ESlateVisibility::Collapsed);
		WidgetTree->RootWidget = Canvas;
	}
	return Super::RebuildWidget();
}

void UDAUIDiscoveryBanner::Enqueue(const FDAUIJournalBanner& Banner)
{
	if (!Banner.IsEmpty() && Queue.Num() < DAUIDiscoveryBannerPrivate::MaxQueued)
	{
		Queue.Add(Banner);
	}
}

void UDAUIDiscoveryBanner::ShowNext()
{
	using namespace DAUIDiscoveryBannerPrivate;
	const FDAUIJournalBanner Banner = Queue[0];
	Queue.RemoveAt(0);
	TitleText->SetText(Banner.Title);
	BodyText->SetText(Banner.Body);
	const float Shortest = GetDefault<UDAUIJournalSettings>()->BannerSeconds;
	Life = FMath::Clamp(Banner.Body.ToString().Len() / LettersPerSecond, Shortest, FMath::Max(Shortest, MaxSeconds));
	Age = 0.f;
	Frame->SetRenderOpacity(0.f);
	Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UDAUIDiscoveryBanner::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	using namespace DAUIDiscoveryBannerPrivate;
	if (!Frame)
	{
		return;
	}
	if (Life > 0.f)
	{
		Age += InDeltaTime;
		if (Age < Life)
		{
			Frame->SetRenderOpacity(FMath::Clamp(FMath::Min(Age, Life - Age) / FadeSeconds, 0.f, 1.f));
			return;
		}
		Life = 0.f;
		Frame->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (!Queue.IsEmpty())
	{
		ShowNext();
	}
}
