// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIDeathReplay.h"

#include "Blueprint/WidgetTree.h"
#include "Combat/DACombatFeedbackSubsystem.h"
#include "Combat/DACombatTuning.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAUIDeathReplayLogic.h"
#include "DAUISettings.h"
#include "DAUIWidgets.h"
#include "Engine/World.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "DAUIDeathReplay"

namespace
{
	constexpr float PlanPixels = 320.f;
	/** In replay time: how long an arrow flies before its blow lands, and how long it fades after. */
	constexpr float ArrowFlySeconds = 0.35f;
	constexpr float ArrowFadeSeconds = 0.9f;

	FLinearColor HitColor(const FDAReplayHit& Hit)
	{
		switch (Hit.GetOutcome())
		{
		case EDACombatHitOutcome::Avoided:
		case EDACombatHitOutcome::Parried: return DAUIBuild::GoodColor();
		case EDACombatHitOutcome::Blocked: return DAUIBuild::DimTextColor();
		default: return Hit.bCritical ? DAUIBuild::AccentColor() : DAUIBuild::BadColor();
		}
	}
}

// ---- The plan ----

void UDAUIDeathReplayPlan::Show(const FDADeathReplay* InReplay, float InSeconds, double InRadius)
{
	Replay = InReplay;
	Seconds = InSeconds;
	Radius = InRadius;
}

int32 UDAUIDeathReplayPlan::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const FVector2D Area(AllottedGeometry.GetLocalSize());
	const double Size = FMath::Min(Area.X, Area.Y);
	if (!Replay || Size < 8.0)
	{
		return Layer;
	}
	const FLinearColor Fade = InWidgetStyle.GetColorAndOpacityTint();
	auto Place = [this, Size](const FVector2D& Offset) { return DAUIDeathReplayLogic::ToPlan(Offset, Radius, Size); };
	auto DrawLine = [&](const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness)
	{
		FSlateDrawElement::MakeLines(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color * Fade, true, Thickness);
	};
	// Yaw 0 is north, and grows towards east.
	auto Towards = [](float Yaw) { return FVector2D(FMath::Sin(FMath::DegreesToRadians(Yaw)), -FMath::Cos(FMath::DegreesToRadians(Yaw))); };
	auto DrawArc = [&](const FVector2D& Middle, double Distance, float FromYaw, float ToYaw, const FLinearColor& Color, float Thickness)
	{
		constexpr int32 Segments = 16;
		TArray<FVector2f> Points;
		for (int32 Index = 0; Index <= Segments; ++Index)
		{
			Points.Add(FVector2f(Middle + Towards(FMath::Lerp(FromYaw, ToYaw, static_cast<float>(Index) / Segments)) * Distance));
		}
		DrawLine(Points, Color, Thickness);
	};

	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 10);
	const float GuardArc = FDACombatTuningSettings::Get().GuardArcDegrees;
	for (int32 Index = 0; Index < Replay->Bodies.Num(); ++Index)
	{
		const FDAReplayBody& Body = Replay->Bodies[Index];
		FVector2D Offset;
		float Yaw = 0.f;
		EDAReplayPose Pose = EDAReplayPose::None;
		if (!DAUIDeathReplayLogic::StepAt(Body, Seconds, Offset, Yaw, Pose))
		{
			continue;
		}
		const bool bYou = Index == 0;
		const FVector2D Middle = Place(Offset);
		const FLinearColor Color = bYou ? DAUIBuild::TextColor() : DAUIBuild::BadColor();
		DrawArc(Middle, 7.0, 0.f, 360.f, Color, bYou ? 3.f : 2.f);
		DrawLine({ FVector2f(Middle), FVector2f(Middle + Towards(Yaw) * 13.0) }, Color, 2.f);
		if (Pose == EDAReplayPose::Guarding)
		{
			DrawArc(Middle, 16.0, Yaw - GuardArc * 0.5f, Yaw + GuardArc * 0.5f, DAUIBuild::GoodColor(), 3.f);
		}
		else if (Pose == EDAReplayPose::Dodging)
		{
			DrawArc(Middle, 12.0, 0.f, 360.f, DAUIBuild::GoodColor(), 1.f);
		}
		const FText Name = bYou ? LOCTEXT("You", "You") : Body.Name;
		FSlateDrawElement::MakeText(OutDrawElements, Layer + 1,
			AllottedGeometry.ToPaintGeometry(FVector2f(160.f, 16.f), FSlateLayoutTransform(FVector2f(Middle + FVector2D(14.0, 6.0)))),
			Name, Font, ESlateDrawEffect::None, Color * Fade);
	}

	for (const FDAReplayHit& Hit : Replay->Hits)
	{
		const float Since = Seconds - Hit.TimeMs / 1000.f;
		if (Since < -ArrowFlySeconds || Since > ArrowFadeSeconds)
		{
			continue;
		}
		const FVector2D Tail = Place(FVector2D(Hit.From));
		const FVector2D Aim = Place(FVector2D(Hit.To));
		const FVector2D Direction = (Aim - Tail).GetSafeNormal();
		if (Direction.IsNearlyZero())
		{
			continue;
		}
		const FVector2D Tip = FMath::Lerp(Tail, Aim, static_cast<double>(FMath::Clamp(1.f + Since / ArrowFlySeconds, 0.f, 1.f)));
		FLinearColor Color = HitColor(Hit);
		Color.A *= Since > 0.f ? 1.f - Since / ArrowFadeSeconds : 1.f;
		const float Thickness = Hit.bHeavy ? 5.f : 3.f;
		DrawLine({ FVector2f(Tail), FVector2f(Tip) }, Color, Thickness);
		const FVector2D Side(-Direction.Y, Direction.X);
		const FVector2D Barb = Tip - Direction * 11.0;
		DrawLine({ FVector2f(Barb + Side * 7.0), FVector2f(Tip), FVector2f(Barb - Side * 7.0) }, Color, Thickness);
	}
	return Layer + 1;
}

// ---- The panel ----

TSharedRef<SWidget> UDAUIDeathReplay::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UWidgetTree& Tree = *WidgetTree;
		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();

		UHorizontalBox* Top = Tree.ConstructWidget<UHorizontalBox>();
		Top->AddChildToHorizontalBox(DAUIBuild::BoldText(Tree, LOCTEXT("Title", "The lesson"), 18, DAUIBuild::AccentColor()))
			->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		SpeedText = DAUIBuild::Text(Tree, FText::GetEmpty(), 12, DAUIBuild::DimTextColor());
		Top->AddChildToHorizontalBox(SpeedText)->SetVerticalAlignment(VAlign_Center);
		Column->AddChildToVerticalBox(Top);
		Column->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 2.f, 0.f, 6.f));

		USizeBox* PlanBox = Tree.ConstructWidget<USizeBox>();
		PlanBox->SetWidthOverride(PlanPixels);
		PlanBox->SetHeightOverride(PlanPixels);
		Plan = Tree.ConstructWidget<UDAUIDeathReplayPlan>(UDAUIDeathReplayPlan::StaticClass());
		PlanBox->AddChild(Plan);
		Column->AddChildToVerticalBox(DAUIBuild::Inset(Tree, PlanBox))->SetHorizontalAlignment(HAlign_Center);

		Rows = Tree.ConstructWidget<UVerticalBox>();
		Column->AddChildToVerticalBox(Rows)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

		LessonText = DAUIBuild::Text(Tree, FText::GetEmpty(), 15, DAUIBuild::AccentColor());
		LessonText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(LessonText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

		KeysText = DAUIBuild::Text(Tree, FText::GetEmpty(), 12, DAUIBuild::DimTextColor());
		Column->AddChildToVerticalBox(KeysText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

		UBorder* Frame = Tree.ConstructWidget<UBorder>();
		DAUIBuild::StyleWindow(Frame);
		Frame->SetPadding(FMargin(16.f, 12.f));
		Frame->SetContent(Column);
		USizeBox* Width = Tree.ConstructWidget<USizeBox>();
		Width->SetWidthOverride(520.f);
		Width->AddChild(Frame);

		// Off to the left, so the player can see where they are walking.
		UOverlay* Screen = Tree.ConstructWidget<UOverlay>();
		UOverlaySlot* Slot_Frame = Screen->AddChildToOverlay(Width);
		Slot_Frame->SetHorizontalAlignment(HAlign_Left);
		Slot_Frame->SetVerticalAlignment(VAlign_Center);
		Slot_Frame->SetPadding(FMargin(32.f, 0.f, 0.f, 0.f));
		Tree.RootWidget = Screen;
	}
	SetVisibility(bShowing ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	return Super::RebuildWidget();
}

void UDAUIDeathReplay::NativeConstruct()
{
	Super::NativeConstruct();
	UDACombatFeedbackSubsystem* Feedback = GetWorld() ? GetWorld()->GetSubsystem<UDACombatFeedbackSubsystem>() : nullptr;
	if (Feedback && !HitHandle.IsValid())
	{
		HitHandle = Feedback->OnHit.AddUObject(this, &UDAUIDeathReplay::HandleHit);
	}
}

void UDAUIDeathReplay::NativeDestruct()
{
	if (UDACombatFeedbackSubsystem* Feedback = GetWorld() ? GetWorld()->GetSubsystem<UDACombatFeedbackSubsystem>() : nullptr)
	{
		Feedback->OnHit.Remove(HitHandle);
	}
	HitHandle.Reset();
	Super::NativeDestruct();
}

void UDAUIDeathReplay::HandleHit(const FDAHitFeedback& Hit, bool bTaken)
{
	if (bTaken && GetDefault<UDAUISettings>()->bDeathReplayClosesWhenHit)
	{
		Stop();
	}
}

void UDAUIDeathReplay::Play(const FDADeathReplay& InReplay)
{
	Replay = InReplay;
	Restart();
}

void UDAUIDeathReplay::Restart()
{
	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	Seconds = DAUIDeathReplayLogic::StartSeconds(Replay, Settings->DeathReplayLeadSeconds);
	Radius = DAUIDeathReplayLogic::ViewRadius(Replay, Seconds, Settings->DeathReplayViewRadius);
	HeldSeconds = 0.f;
	HitsListed = INDEX_NONE;
	bShowing = true;
	LessonText->SetText(FText::GetEmpty());
	SpeedText->SetText(FText::Format(LOCTEXT("Speed", "{0} speed"), FText::AsPercent(Settings->DeathReplaySpeed)));
	KeysText->SetText(FText::Format(LOCTEXT("Keys", "[{0}] skip    [{1}] again"),
		Settings->DeathReplaySkipKey.GetDisplayName(), Settings->DeathReplayAgainKey.GetDisplayName()));
	Plan->Show(&Replay, Seconds, Radius);
	RefreshRows();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UDAUIDeathReplay::Stop()
{
	bShowing = false;
	SetVisibility(ESlateVisibility::Collapsed);
}

void UDAUIDeathReplay::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bShowing)
	{
		return;
	}
	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	const bool bWasPlaying = Seconds < Replay.Seconds;
	Seconds += InDeltaTime * FMath::Max(0.05f, Settings->DeathReplaySpeed);
	if (Seconds >= Replay.Seconds)
	{
		if (bWasPlaying)
		{
			const FText Lesson = Settings->bDeathReplayShowLesson ? DAUIDeathReplayLogic::Lesson(Replay) : FText::GetEmpty();
			const FText Deathward = DAUIDeathReplayLogic::DeathwardLine(Replay.Deathward);
			LessonText->SetText(Lesson.IsEmpty() ? Deathward : Deathward.IsEmpty() ? Lesson
				: FText::Format(LOCTEXT("TwoLines", "{0}\n{1}"), Deathward, Lesson));
		}
		HeldSeconds += InDeltaTime;
		if (HeldSeconds >= Settings->DeathReplayHoldSeconds)
		{
			Stop();
			return;
		}
	}
	Plan->Show(&Replay, Seconds, Radius);
	RefreshRows();
}

void UDAUIDeathReplay::RefreshRows()
{
	int32 Landed = 0;
	while (Landed < Replay.Hits.Num() && Replay.Hits[Landed].TimeMs <= Seconds * 1000.f)
	{
		++Landed;
	}
	if (Landed == HitsListed)
	{
		return;
	}
	HitsListed = Landed;
	DAUIBuild::Clear(Rows);
	UWidgetTree& Tree = *WidgetTree;
	const UDAUISettings* Settings = GetDefault<UDAUISettings>();
	FNumberFormattingOptions OneDecimal;
	OneDecimal.SetMinimumFractionalDigits(1);
	OneDecimal.SetMaximumFractionalDigits(1);
	for (int32 Index = FMath::Max(0, Landed - Settings->DeathReplayRows); Index < Landed; ++Index)
	{
		const FDAReplayHit& Hit = Replay.Hits[Index];
		const float Before = Replay.Seconds - Hit.TimeMs / 1000.f;
		Rows->AddChildToVerticalBox(DAUIBuild::Text(Tree, FText::Format(LOCTEXT("Row", "-{0} s  {1}: {2}"),
			FText::AsNumber(FMath::Max(0.f, Before), &OneDecimal), DAUIDeathReplayLogic::Blow(Hit), DAUIDeathReplayLogic::OutcomeName(Hit)),
			13, HitColor(Hit)));
		const FText Maths = Settings->bDeathReplayShowMaths ? DAUIDeathReplayLogic::Maths(Hit) : FText::GetEmpty();
		const FText Cost = DAUIDeathReplayLogic::Cost(Hit);
		const FText Detail = Maths.IsEmpty() ? Cost : Cost.IsEmpty() ? Maths : FText::Format(LOCTEXT("Detail", "{0}   ({1})"), Maths, Cost);
		if (!Detail.IsEmpty())
		{
			UTextBlock* Line = DAUIBuild::Text(Tree, Detail, 12, DAUIBuild::DimTextColor());
			Line->SetAutoWrapText(true);
			Rows->AddChildToVerticalBox(Line)->SetPadding(FMargin(18.f, 0.f, 0.f, 3.f));
		}
	}
}

#undef LOCTEXT_NAMESPACE
