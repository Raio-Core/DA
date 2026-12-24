// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIHud.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Combat/DACombatHudSettings.h"
#include "Combat/DALockOnComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "DAUIEscortMarker.h"
#include "DAUIHudLogic.h"
#include "DAUIQuestLogic.h"
#include "DAUIUserPrefs.h"
#include "DAQuestComponent.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "DAUIMapLogic.h"
#include "DAUIMinimap.h"
#include "DAUIMinimapSettings.h"
#include "DAUIPartyFrame.h"
#include "DAUISettings.h"
#include "DAUIWeatherWidget.h"
#include "GameFramework/PlayerController.h"
#include "Guide/DAUIGuideSubsystem.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Loop/DAUILoopText.h"
#include "World/DAWorldEnvironment.h"
#include "DAUIWidgets.h"

#define LOCTEXT_NAMESPACE "DAUIHud"

namespace
{
	UProgressBar* MakeBar(UWidgetTree& Tree, UVerticalBox* Parent, float Width, float Height, DAUIBuild::EBar Kind, const FLinearColor& Fill)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(Height);
		UProgressBar* Bar = Tree.ConstructWidget<UProgressBar>();
		Bar->SetPercent(0.f);
		DAUIBuild::StyleBar(Bar, Kind, Fill);
		Box->AddChild(Bar);
		Parent->AddChildToVerticalBox(Box)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
		return Bar;
	}
}

TSharedRef<SWidget> UDAUIHud::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();

		// Vitals, bottom left.
		UVerticalBox* Vitals = WidgetTree->ConstructWidget<UVerticalBox>();
		HealthText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 13);
		Vitals->AddChildToVerticalBox(HealthText);
		HealthBar = MakeBar(*WidgetTree, Vitals, 320.f, 18.f, DAUIBuild::EBar::Health, FLinearColor(0.75f, 0.15f, 0.12f));
		ShieldBar = MakeBar(*WidgetTree, Vitals, 320.f, 6.f, DAUIBuild::EBar::Shield, FLinearColor(0.35f, 0.6f, 0.9f));
		StaminaText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 13);
		Vitals->AddChildToVerticalBox(StaminaText);
		StaminaBar = MakeBar(*WidgetTree, Vitals, 320.f, 12.f, DAUIBuild::EBar::Stamina, FLinearColor(0.85f, 0.7f, 0.2f));
		PostureText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 12);
		Vitals->AddChildToVerticalBox(PostureText);
		PostureBar = MakeBar(*WidgetTree, Vitals, 320.f, 8.f, DAUIBuild::EBar::Stamina, FLinearColor(0.92f, 0.55f, 0.18f));
		ShieldDurabilityText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 12);
		ShieldDurabilityText->SetVisibility(ESlateVisibility::Collapsed);
		Vitals->AddChildToVerticalBox(ShieldDurabilityText);
		ShieldDurabilityBar = MakeBar(*WidgetTree, Vitals, 320.f, 8.f, DAUIBuild::EBar::Shield, FDACombatHudSettings::Get().ShieldColor);
		ShieldDurabilityBar->SetVisibility(ESlateVisibility::Collapsed);
		ManaBar = MakeBar(*WidgetTree, Vitals, 320.f, 8.f, DAUIBuild::EBar::Mana, FLinearColor(0.4f, 0.35f, 0.85f));
		ManaBar->SetVisibility(ESlateVisibility::Collapsed);
		CombatStatusText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 14);
		Vitals->AddChildToVerticalBox(CombatStatusText);
		DodgeText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 12);
		Vitals->AddChildToVerticalBox(DodgeText);
		SupplyText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 12, DAUIBuild::DimTextColor());
		Vitals->AddChildToVerticalBox(SupplyText);

		UCanvasPanelSlot* VitalsSlot = Canvas->AddChildToCanvas(Vitals);
		VitalsSlot->SetAnchors(FAnchors(0.f, 1.f, 0.f, 1.f));
		VitalsSlot->SetAlignment(FVector2D(0.f, 1.f));
		VitalsSlot->SetPosition(FVector2D(24.f, -24.f));
		VitalsSlot->SetAutoSize(true);

		// Cold, wet and warm signs beside the stamina bar, and frost on the screen edges. Covers the screen, under everything else.
		WeatherSigns = CreateWidget<UDAUIWeatherWidget>(this, UDAUIWeatherWidget::StaticClass());
		if (WeatherSigns)
		{
			WeatherSigns->SetStaminaBar(StaminaBar);
			WeatherSigns->SetVisibility(ESlateVisibility::HitTestInvisible);
			UCanvasPanelSlot* WeatherSlot = Canvas->AddChildToCanvas(WeatherSigns);
			WeatherSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			WeatherSlot->SetOffsets(FMargin(0.f));
			WeatherSlot->SetZOrder(-1);
		}

		// World Clock, Season & Weather, top centre (replaces redundant large compass; minimap has its own compass).
		WorldClockText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 15, DAUIBuild::AccentColor());
		UCanvasPanelSlot* ClockSlot = Canvas->AddChildToCanvas(WorldClockText);
		ClockSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
		ClockSlot->SetAlignment(FVector2D(0.5f, 0.f));
		ClockSlot->SetPosition(FVector2D(0.f, 16.f));
		ClockSlot->SetAutoSize(true);

		// Lock-on target banner, below compass.
		LockOnBox = WidgetTree->ConstructWidget<UVerticalBox>();
		LockOnNameText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 15, DAUIBuild::AccentColor());
		LockOnNameText->SetJustification(ETextJustify::Center);
		LockOnBox->AddChildToVerticalBox(LockOnNameText);
		LockOnHealthBar = MakeBar(*WidgetTree, LockOnBox, 260.f, 10.f, DAUIBuild::EBar::Health, FLinearColor(0.85f, 0.2f, 0.16f));
		LockOnBox->SetVisibility(ESlateVisibility::Collapsed);
		UCanvasPanelSlot* LockOnSlot = Canvas->AddChildToCanvas(LockOnBox);
		LockOnSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
		LockOnSlot->SetAlignment(FVector2D(0.5f, 0.f));
		LockOnSlot->SetPosition(FVector2D(0.f, 48.f));
		LockOnSlot->SetAutoSize(true);

		// Toast banner, lower-centre, on a dark pill so it reads over bright sky and snow.
		ToastText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 16, DAUIBuild::AccentColor());
		ToastText->SetJustification(ETextJustify::Center);
		UBorder* ToastPill = WidgetTree->ConstructWidget<UBorder>();
		ToastPill->SetBrushColor(FLinearColor(0.035f, 0.024f, 0.016f, 0.82f));
		ToastPill->SetPadding(FMargin(18.f, 8.f));
		ToastPill->AddChild(ToastText);
		ToastPill->SetVisibility(ESlateVisibility::Collapsed);
		ToastBox = ToastPill;
		UCanvasPanelSlot* ToastSlot = Canvas->AddChildToCanvas(ToastPill);
		ToastSlot->SetAnchors(FAnchors(0.5f, 0.82f, 0.5f, 0.82f));
		ToastSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ToastSlot->SetAutoSize(true);

		// First-time hint, upper middle, below the discovery banner: one line and the key that puts it away.
		UBorder* HintPill = WidgetTree->ConstructWidget<UBorder>();
		HintPill->SetBrushColor(FLinearColor(0.035f, 0.024f, 0.016f, 0.82f));
		HintPill->SetPadding(FMargin(16.f, 7.f, 10.f, 7.f));
		UHorizontalBox* HintRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		HintText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 15);
		HintRow->AddChildToHorizontalBox(HintText)->SetVerticalAlignment(VAlign_Center);
		UTextBlock* HintKeyLabel = nullptr;
		UBorder* HintCap = DAUIBuild::KeyCap(*WidgetTree, FText::GetEmpty(), HintKeyLabel, 11);
		HintKeyText = HintKeyLabel;
		UHorizontalBoxSlot* HintCapSlot = HintRow->AddChildToHorizontalBox(HintCap);
		HintCapSlot->SetVerticalAlignment(VAlign_Center);
		HintCapSlot->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f));
		HintPill->AddChild(HintRow);
		HintPill->SetVisibility(ESlateVisibility::Collapsed);
		HintBox = HintPill;
		UCanvasPanelSlot* HintSlot = Canvas->AddChildToCanvas(HintPill);
		HintSlot->SetAnchors(FAnchors(0.5f, 0.27f, 0.5f, 0.27f));
		HintSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		HintSlot->SetAutoSize(true);

		// Compact combat controls legend, bottom right.
		ControlsText = DAUIBuild::Text(*WidgetTree,
			LOCTEXT("ControlsLegend", "LMB Light  |  MMB Heavy  |  RMB Block/Parry  |  Alt Dodge  |  X Bandage  |  Tab Lock-On"),
			12, DAUIBuild::DimTextColor());
		UCanvasPanelSlot* ControlsSlot = Canvas->AddChildToCanvas(ControlsText);
		ControlsSlot->SetAnchors(FAnchors(1.f, 1.f, 1.f, 1.f));
		ControlsSlot->SetAlignment(FVector2D(1.f, 1.f));
		ControlsSlot->SetPosition(FVector2D(-24.f, -20.f));
		ControlsSlot->SetAutoSize(true);

		// Interaction prompt, just below the centre of the screen: a key cap and what it does, on a dark pill.
		UBorder* PromptPill = WidgetTree->ConstructWidget<UBorder>();
		PromptPill->SetBrushColor(FLinearColor(0.035f, 0.024f, 0.016f, 0.78f));
		PromptPill->SetPadding(FMargin(10.f, 6.f, 14.f, 6.f));
		UHorizontalBox* PromptRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		UTextBlock* KeyLabel = nullptr;
		UBorder* Cap = DAUIBuild::KeyCap(*WidgetTree, FText::GetEmpty(), KeyLabel, 15);
		PromptKeyText = KeyLabel;
		PromptKeyCap = Cap;
		PromptRow->AddChildToHorizontalBox(Cap)->SetVerticalAlignment(VAlign_Center);
		PromptText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 18);
		UHorizontalBoxSlot* PromptLabelSlot = PromptRow->AddChildToHorizontalBox(PromptText);
		PromptLabelSlot->SetVerticalAlignment(VAlign_Center);
		PromptLabelSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		PromptPill->AddChild(PromptRow);
		PromptPill->SetVisibility(ESlateVisibility::Collapsed);
		PromptBox = PromptPill;
		UCanvasPanelSlot* PromptSlot = Canvas->AddChildToCanvas(PromptPill);
		PromptSlot->SetAnchors(FAnchors(0.5f, 0.6f, 0.5f, 0.6f));
		PromptSlot->SetAlignment(FVector2D(0.5f, 0.f));
		PromptSlot->SetAutoSize(true);

		// Quest tracker, right edge, below where the minimap sits by default.
		{
			UBorder* TrackerPanel = WidgetTree->ConstructWidget<UBorder>();
			TrackerPanel->SetBrushColor(FLinearColor(0.035f, 0.024f, 0.016f, 0.55f));
			TrackerPanel->SetPadding(FMargin(12.f, 8.f));
			UVerticalBox* TrackerColumn = WidgetTree->ConstructWidget<UVerticalBox>();
			TrackerTitle = DAUIBuild::BoldText(*WidgetTree, LOCTEXT("TrackerTitle", "Work in hand"), 13, DAUIBuild::AccentColor());
			TrackerColumn->AddChildToVerticalBox(TrackerTitle);
			TrackerColumn->AddChildToVerticalBox(DAUIBuild::Divider(*WidgetTree))->SetPadding(FMargin(0.f, 3.f, 0.f, 4.f));
			TrackerList = WidgetTree->ConstructWidget<UVerticalBox>();
			TrackerColumn->AddChildToVerticalBox(TrackerList);
			USizeBox* TrackerWidth = WidgetTree->ConstructWidget<USizeBox>();
			TrackerWidth->SetWidthOverride(260.f);
			TrackerWidth->AddChild(TrackerColumn);
			TrackerPanel->AddChild(TrackerWidth);
			TrackerPanel->SetVisibility(ESlateVisibility::Collapsed);
			TrackerBox = TrackerPanel;
			UCanvasPanelSlot* TrackerSlot = Canvas->AddChildToCanvas(TrackerPanel);
			TrackerSlot->SetAnchors(FAnchors(1.f, 0.5f, 1.f, 0.5f));
			TrackerSlot->SetAlignment(FVector2D(1.f, 0.5f));
			TrackerSlot->SetPosition(FVector2D(-24.f, 0.f));
			TrackerSlot->SetAutoSize(true);
		}

		// Minimap, in a corner the player picks (top right by default). It places its own slot from the saved layout.
		if (GetDefault<UDAUIMinimapSettings>()->bEnabled)
		{
			Minimap = CreateWidget<UDAUIMinimap>(this, UDAUIMinimap::StaticClass());
			if (Minimap)
			{
				Canvas->AddChildToCanvas(Minimap);
			}
		}

		// Escort line, top centre, below the clock and the lock-on banner. The HUD's tick shows, hides and turns it.
		EscortMarker = WidgetTree->ConstructWidget<UDAUIEscortMarker>(UDAUIEscortMarker::StaticClass());
		if (EscortMarker)
		{
			EscortMarker->SetVisibility(ESlateVisibility::Collapsed);
			UCanvasPanelSlot* EscortSlot = Canvas->AddChildToCanvas(EscortMarker);
			EscortSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
			EscortSlot->SetAlignment(FVector2D(0.5f, 0.f));
			EscortSlot->SetPosition(GetDefault<UDAUISettings>()->EscortMarkerOffset);
			EscortSlot->SetAutoSize(true);
		}

		// Party frame, top left. It hides itself when there is no party and no invite.
		const TSoftClassPtr<UDAUIPartyFrame>& FrameClassRef = GetDefault<UDAUISettings>()->PartyFrameClass;
		TSubclassOf<UDAUIPartyFrame> FrameClass = FrameClassRef.IsNull() ? nullptr : FrameClassRef.LoadSynchronous();
		PartyFrame = WidgetTree->ConstructWidget<UDAUIPartyFrame>(FrameClass ? FrameClass.Get() : UDAUIPartyFrame::StaticClass());
		if (PartyFrame)
		{
			UCanvasPanelSlot* PartySlot = Canvas->AddChildToCanvas(PartyFrame);
			PartySlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
			PartySlot->SetAlignment(FVector2D(0.f, 0.f));
			PartySlot->SetPosition(FVector2D(24.f, 96.f));
			PartySlot->SetAutoSize(true);
		}

		WidgetTree->RootWidget = Canvas;
	}
	return Super::RebuildWidget();
}

void UDAUIHud::SetInteractionPrompt(const FText& Key, const FText& Prompt)
{
	if (!PromptText || !PromptBox)
	{
		return;
	}
	PromptText->SetText(Prompt);
	PromptKeyText->SetText(Key);
	PromptKeyCap->SetVisibility(Key.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	PromptBox->SetVisibility(Prompt.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UDAUIHud::UpdateTracker()
{
	if (!TrackerBox || !TrackerList)
	{
		return;
	}
	const APlayerState* PS = GetOwningPlayerState();
	const UDAQuestComponent* Quests = PS ? PS->FindComponentByClass<UDAQuestComponent>() : nullptr;
	TArray<FDAQuestView> Log = Quests ? Quests->GetActiveView() : TArray<FDAQuestView>();
	Log.RemoveAll([](const FDAQuestView& Q) { return !DAUIQuestLogic::CanAbandon(Q); }); // only work still in hand
	DAUIQuestLogic::SortLog(Log);
	constexpr int32 MaxShown = 3;
	if (Log.Num() > MaxShown)
	{
		Log.SetNum(MaxShown);
	}

	UDAUIGuideSubsystem* Guide = GetWorld() ? GetWorld()->GetSubsystem<UDAUIGuideSubsystem>() : nullptr;
	if (Guide && Guide->TakeFinished())
	{
		PushToast(LOCTEXT("GuideFinished", "You know your way around now. The rest is yours to find."), 6.f);
	}
	FDAUIGuideView GuideView;
	const bool bShowGuide = Guide && Guide->GetView(GuideView);

	if (!UDAUIUserPrefs::Get().bShowQuestTracker)
	{
		Log.Reset();
	}
	const bool bShow = bShowGuide || !Log.IsEmpty();
	FString Signature = bShow ? TEXT("1") : TEXT("0");
	if (bShowGuide)
	{
		Signature += FString::Printf(TEXT("|guide:%d:%s:%s"), GuideView.Done, *GuideView.Title.ToString(), *GuideView.Detail.ToString());
	}
	for (const FDAQuestView& Q : Log)
	{
		Signature += FString::Printf(TEXT("|%lld:%d:%d:%d:%d"), Q.QuestId, static_cast<int32>(Q.Status), Q.Progress, FMath::FloorToInt(Q.SimHoursLeft),
			static_cast<int32>(Q.EscortStage));
	}
	if (Signature == TrackerSignature)
	{
		return;
	}
	TrackerSignature = Signature;
	TrackerBox->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	TrackerTitle->SetText(bShowGuide
		? FText::Format(LOCTEXT("GuideTitle", "First steps  {0} / {1}"), FText::AsNumber(GuideView.Done), FText::AsNumber(GuideView.Total))
		: LOCTEXT("TrackerTitle", "Work in hand"));
	TrackerList->ClearChildren();
	if (bShowGuide)
	{
		TrackerList->AddChildToVerticalBox(DAUIBuild::BoldText(*WidgetTree, GuideView.Title, 13));
		UTextBlock* GuideDetail = DAUIBuild::Text(*WidgetTree, GuideView.Detail, 12, DAUIBuild::DimTextColor());
		GuideDetail->SetAutoWrapText(true);
		TrackerList->AddChildToVerticalBox(GuideDetail)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		if (!Log.IsEmpty())
		{
			TrackerList->AddChildToVerticalBox(DAUIBuild::BoldText(*WidgetTree, LOCTEXT("TrackerTitle", "Work in hand"), 13, DAUIBuild::AccentColor()));
		}
	}
	for (const FDAQuestView& Q : Log)
	{
		const bool bReady = Q.Status == EDAQuestStatus::ReadyToTurnIn;
		UTextBlock* Title = DAUIBuild::BoldText(*WidgetTree, FText::FromString(Q.Title), 13, bReady ? DAUIBuild::GoodColor() : DAUIBuild::TextColor());
		Title->SetAutoWrapText(true);
		TrackerList->AddChildToVerticalBox(Title);
		FText Detail;
		if (Q.Kind == EDAQuestKind::Escort)
		{
			// On the road the clock no longer matters by default, so only the step is shown.
			Detail = bReady || Q.EscortStage != EDAEscortStage::NotStarted
				? DAUIQuestLogic::EscortStep(Q)
				: FText::Format(LOCTEXT("TrackerEscort", "{0}  -  {1} left"), DAUIQuestLogic::EscortStep(Q), DAUIQuestLogic::TimeLeft(Q.SimHoursLeft));
		}
		else if (bReady)
		{
			Detail = FText::Format(LOCTEXT("TrackerReady", "Return to {0}"), FText::FromString(Q.GiverName));
		}
		else if (Q.Kind == EDAQuestKind::Deliver)
		{
			Detail = FText::Format(LOCTEXT("TrackerBring", "Bring to {0}  -  {1} left"), FText::FromString(Q.GiverName), DAUIQuestLogic::TimeLeft(Q.SimHoursLeft));
		}
		else
		{
			Detail = FText::Format(LOCTEXT("TrackerHunt", "{0}  -  {1} left"), DAUIQuestLogic::Progress(Q.Progress, Q.Required), DAUIQuestLogic::TimeLeft(Q.SimHoursLeft));
		}
		UTextBlock* DetailText = DAUIBuild::Text(*WidgetTree, Detail, 12, DAUIBuild::DimTextColor());
		DetailText->SetAutoWrapText(true);
		TrackerList->AddChildToVerticalBox(DetailText)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}
}

void UDAUIHud::UpdateShieldDurability(const ADAPlayerState& PlayerState, const UAbilitySystemComponent& AbilitySystem)
{
	if (!ShieldDurabilityBar || !ShieldDurabilityText)
	{
		return;
	}
	const FDACombatHudSettings& Settings = FDACombatHudSettings::Get();
	const UDAEquipmentComponent* Equipment = PlayerState.GetEquipmentComponent();
	const int32 ShieldSlot = Equipment ? Equipment->GetShieldSlot() : INDEX_NONE;
	const int32 MaxDurability = ShieldSlot == INDEX_NONE ? 0 : Equipment->GetSlotMaxDurability(ShieldSlot);
	const int32 Durability = ShieldSlot == INDEX_NONE ? 0 : Equipment->GetSlotDurability(ShieldSlot);
	const bool bLow = DAUIHudLogic::IsShieldLow(Durability, MaxDurability, Settings.ShieldLowFraction);
	const bool bShow = DAUIHudLogic::ShowShieldDurability(Settings.ShieldDurability, MaxDurability,
		AbilitySystem.HasMatchingGameplayTag(DAGameplayTags::State_Blocking), bLow);

	ShieldDurabilityBar->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	ShieldDurabilityText->SetVisibility(bShow && Settings.bShowShieldNumbers ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow)
	{
		return;
	}
	ShieldDurabilityBar->SetPercent(DAUIHudLogic::Fraction(static_cast<float>(Durability), static_cast<float>(MaxDurability)));
	ShieldDurabilityBar->SetFillColorAndOpacity(bLow ? Settings.ShieldLowColor : Settings.ShieldColor);
	const FText Name = DAUILoopText::ItemName(this, Equipment->GetEquippedItem(ShieldSlot));
	ShieldDurabilityText->SetText(Durability > 0
		? FText::Format(LOCTEXT("ShieldDurability", "{0} {1} / {2}"), Name, FText::AsNumber(Durability), FText::AsNumber(MaxDurability))
		: FText::Format(LOCTEXT("ShieldBroken", "{0} - broken"), Name));
	ShieldDurabilityText->SetColorAndOpacity(FSlateColor(bLow ? Settings.ShieldLowColor : DAUIBuild::TextColor()));
}

void UDAUIHud::UpdateHint(float DeltaSeconds)
{
	UDAUIGuideSubsystem* Guide = GetWorld() ? GetWorld()->GetSubsystem<UDAUIGuideSubsystem>() : nullptr;
	if (!Guide || !HintBox || !HintText || !HintKeyText)
	{
		return;
	}
	const FText Hint = Guide->TickHint(DeltaSeconds);
	if (!Hint.IsEmpty())
	{
		HintText->SetText(Hint);
		HintKeyText->SetText(UDAUIUserPrefs::Get().GetHotkey(EDAUIHotkey::DismissHint).GetDisplayName());
	}
	HintBox->SetVisibility(Hint.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UDAUIHud::PushToast(const FText& Message, float DurationSeconds)
{
	if (ToastText && ToastBox)
	{
		ToastText->SetText(Message);
		ToastBox->SetRenderOpacity(1.f);
		ToastBox->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		ToastTimeRemaining = Message.IsEmpty() ? 0.f : FMath::Max(0.5f, DurationSeconds);
	}
}

void UDAUIHud::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (ToastTimeRemaining > 0.f && ToastBox)
	{
		ToastTimeRemaining = FMath::Max(0.f, ToastTimeRemaining - InDeltaTime);
		if (ToastTimeRemaining <= 0.f)
		{
			ToastBox->SetVisibility(ESlateVisibility::Collapsed);
		}
		else if (ToastTimeRemaining < 0.75f)
		{
			ToastBox->SetRenderOpacity(ToastTimeRemaining / 0.75f);
		}
	}

	UpdateHint(InDeltaTime);

	SecondsSinceTrackerUpdate += InDeltaTime;
	if (SecondsSinceTrackerUpdate >= 0.5f)
	{
		SecondsSinceTrackerUpdate = 0.f;
		UpdateTracker();
	}

	if (EscortMarker)
	{
		EscortMarker->Refresh(InDeltaTime);
	}

	if (WorldClockText)
	{
		if (const UDAWorldEnvironmentSubsystem* EnvSub = UDAWorldEnvironmentSubsystem::Get(this))
		{
			if (ADAWorldEnvironment* Env = EnvSub->GetEnvironment())
			{
				const FDASkyState Sky = Env->GetSkyState();
				FDAWeatherReport Weather;
				const TArray<FName> Regions = Env->GetWeatherRegions();
				if (!Regions.IsEmpty())
				{
					Env->GetWeather(Regions[0], Weather);
				}
				WorldClockText->SetText(DAUIHudLogic::FormatWorldClock(
					Sky.DayNumber, Sky.Season, Sky.Hour, Sky.Phase, Weather.State));
			}
		}
	}

	if (const APlayerController* PC = GetOwningPlayer())
	{
		if (LockOnBox)
		{
			const APawn* Pawn = PC->GetPawn();
			const UDALockOnComponent* LockOn = Pawn ? Pawn->FindComponentByClass<UDALockOnComponent>() : nullptr;
			AActor* Target = LockOn ? LockOn->GetLockedTarget() : nullptr;
			if (Target)
			{
				LockOnBox->SetVisibility(ESlateVisibility::HitTestInvisible);
				LockOnNameText->SetText(FText::FromString(Target->GetName()));
				if (const UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target))
				{
					bool bTargetAttr = false;
					const float TargetHP = TargetASC->GetGameplayAttributeValue(UDAAttributeSet::GetHealthAttribute(), bTargetAttr);
					const float TargetMaxHP = TargetASC->GetGameplayAttributeValue(UDAAttributeSet::GetMaxHealthAttribute(), bTargetAttr);
					LockOnHealthBar->SetPercent(DAUIHudLogic::Fraction(TargetHP, TargetMaxHP));
				}
			}
			else
			{
				LockOnBox->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}

	const ADAPlayerState* PS = GetOwningPlayerState<ADAPlayerState>();
	UAbilitySystemComponent* ASC = PS ? PS->GetAbilitySystemComponent() : nullptr;
	if (!ASC || !HealthBar)
	{
		return;
	}

	if (SupplyText)
	{
		if (const UDAInventoryComponent* Inv = PS->GetInventoryComponent())
		{
			const int32 Bandages = Inv->CountItem(FName(TEXT("Item_Bandage")));
			const int32 Poultices = Inv->CountItem(FName(TEXT("Item_HealingPoultice")));
			SupplyText->SetText(FText::FromString(FString::Printf(TEXT("[X] Bandages: %d  |  Poultices: %d"), Bandages, Poultices)));
		}
	}

	bool bFound = false;
	const float Health = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetHealthAttribute(), bFound);
	const float MaxHealth = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetMaxHealthAttribute(), bFound);
	const float Shield = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetShieldAttribute(), bFound);
	const float MaxShield = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetMaxShieldAttribute(), bFound);
	const float Stamina = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetStaminaAttribute(), bFound);
	const float MaxStamina = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetMaxStaminaAttribute(), bFound);
	const float Posture = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetPostureAttribute(), bFound);
	const float MaxPosture = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetMaxPostureAttribute(), bFound);
	const float Mana = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetManaAttribute(), bFound);
	const float MaxMana = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetMaxManaAttribute(), bFound);

	HealthBar->SetPercent(DAUIHudLogic::Fraction(Health, MaxHealth));
	HealthText->SetText(FText::Format(LOCTEXT("Health", "Health {0} / {1}"), FText::AsNumber(FMath::CeilToInt(Health)), FText::AsNumber(FMath::CeilToInt(MaxHealth))));
	ShieldBar->SetVisibility(MaxShield > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	ShieldBar->SetPercent(DAUIHudLogic::Fraction(Shield, MaxShield));
	StaminaBar->SetPercent(DAUIHudLogic::Fraction(Stamina, MaxStamina));
	StaminaText->SetText(FText::Format(LOCTEXT("Stamina", "Stamina {0} / {1}"), FText::AsNumber(FMath::FloorToInt(Stamina)), FText::AsNumber(FMath::FloorToInt(MaxStamina))));
	if (PostureBar && PostureText)
	{
		PostureBar->SetPercent(DAUIHudLogic::Fraction(Posture, MaxPosture));
		PostureText->SetText(FText::Format(LOCTEXT("Posture", "Posture {0} / {1}"), FText::AsNumber(FMath::FloorToInt(Posture)), FText::AsNumber(FMath::FloorToInt(MaxPosture))));
	}
	UpdateShieldDurability(*PS, *ASC);
	ManaBar->SetVisibility(MaxMana > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	ManaBar->SetPercent(DAUIHudLogic::Fraction(Mana, MaxMana));

	if (CombatStatusText)
	{
		const DAUIHudLogic::ECombatStatus CombatStatus = DAUIHudLogic::ResolveCombatStatus(
			ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead),
			ASC->HasMatchingGameplayTag(DAGameplayTags::State_Downed),
			ASC->HasMatchingGameplayTag(DAGameplayTags::State_PostureBroken),
			ASC->HasMatchingGameplayTag(DAGameplayTags::State_Parrying),
			ASC->HasMatchingGameplayTag(DAGameplayTags::State_Blocking),
			ASC->HasMatchingGameplayTag(DAGameplayTags::State_Healing),
			ASC->HasMatchingGameplayTag(DAGameplayTags::State_Invulnerable),
			ASC->HasMatchingGameplayTag(DAGameplayTags::State_Staggered),
			ASC->HasMatchingGameplayTag(DAGameplayTags::State_GuardBroken));
		CombatStatusText->SetText(DAUIHudLogic::CombatStatusText(CombatStatus));
		CombatStatusText->SetColorAndOpacity(FSlateColor(DAUIHudLogic::CombatStatusColor(CombatStatus)));
	}

	// The owning client's copy of these tags is predicted by the dodge ability and is cosmetic; the server decides hits.
	const UDAAbilitySystemComponent* DodgeASC = Cast<UDAAbilitySystemComponent>(ASC);
	const DAUIHudLogic::EDodgeState Dodge = DAUIHudLogic::ResolveDodgeState(
		ASC->HasMatchingGameplayTag(DAGameplayTags::State_Invulnerable),
		ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dodging),
		DodgeASC ? DodgeASC->GetDodgeCooldownRemaining() : 0.f);
	switch (Dodge)
	{
	case DAUIHudLogic::EDodgeState::Invulnerable:
		DodgeText->SetText(LOCTEXT("DodgeIFrames", "DODGE - untouchable"));
		DodgeText->SetColorAndOpacity(FSlateColor(DAUIBuild::AccentColor()));
		break;
	case DAUIHudLogic::EDodgeState::Dodging:
		DodgeText->SetText(LOCTEXT("Dodging", "Dodging..."));
		DodgeText->SetColorAndOpacity(FSlateColor(DAUIBuild::DimTextColor()));
		break;
	case DAUIHudLogic::EDodgeState::Cooldown:
		DodgeText->SetText(LOCTEXT("DodgeCooldown", "Catching your footing..."));
		DodgeText->SetColorAndOpacity(FSlateColor(DAUIBuild::DimTextColor()));
		break;
	default:
		DodgeText->SetText(LOCTEXT("DodgeReady", "Dodge ready"));
		DodgeText->SetColorAndOpacity(FSlateColor(DAUIBuild::DimTextColor()));
		break;
	}
}

#undef LOCTEXT_NAMESPACE
