// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIHud.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Combat/DACombatHudSettings.h"
#include "Combat/DALockOnComponent.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "DAQuestComponent.h"
#include "DAUIEscortMarker.h"
#include "DAUIHudLogic.h"
#include "DAUIMapLogic.h"
#include "DAUIMinimap.h"
#include "DAUIMinimapSettings.h"
#include "DAUIPartyFrame.h"
#include "DAUIQuestLogic.h"
#include "DAUISettings.h"
#include "DAUITheme.h"
#include "DAUIUserPrefs.h"
#include "DAUIWeatherWidget.h"
#include "DAUIWidgets.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Guide/DAUIGuideSubsystem.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Loop/DAUILoopText.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "World/DAWorldEnvironment.h"

#define LOCTEXT_NAMESPACE "DAUIHud"

namespace DAUIHudPrivate
{
	enum EHexSlot : int32
	{
		HexDodge = 0,
		HexGuard = 1,
		HexBandage = 2,
		HexPoultice = 3,
		HexLockOn = 4,
		HexCount = 5
	};

	const FLinearColor WarmBronzeTint(0.92f, 0.86f, 0.76f, 1.0f);
	const FLinearColor IdleHexTint(0.78f, 0.73f, 0.65f, 0.96f);
	const FLinearColor DimHexTint(0.45f, 0.42f, 0.38f, 0.78f);

	void AddBarTickOverlay(UWidgetTree& Tree, UOverlay* GaugeOverlay)
	{
		const UDAUITheme* Theme = DAUIBuild::GetTheme();
		UTexture2D* KitTicks = DAUIBuild::TryLoadOptionalTexture(TEXT("/Game/_rainstoryRPGUI/UI/V1/Textures/T_XP_Bars"));
		if (!KitTicks && (!Theme || !UDAUITheme::IsSet(Theme->BarTickOverlay)))
		{
			return;
		}
		UImage* Ticks = Tree.ConstructWidget<UImage>();
		if (KitTicks)
		{
			Ticks->SetBrushFromTexture(KitTicks);
			Ticks->SetColorAndOpacity(FLinearColor(1.f, 0.95f, 0.85f, 0.28f));
		}
		else
		{
			Ticks->SetBrush(Theme->BarTickOverlay);
			Ticks->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.55f));
		}
		Ticks->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlaySlot* TickSlot = GaugeOverlay->AddChildToOverlay(Ticks);
		TickSlot->SetHorizontalAlignment(HAlign_Fill);
		TickSlot->SetVerticalAlignment(VAlign_Fill);
	}

	USizeBox* MakeLayeredGauge(
		UWidgetTree& Tree,
		float Width,
		float Height,
		DAUIBuild::EBar Kind,
		const FLinearColor& FallbackFill,
		TObjectPtr<UProgressBar>& OutMainBar,
		TObjectPtr<UProgressBar>* OutTrailBar = nullptr,
		const FLinearColor& TrailColor = FLinearColor(0.94f, 0.66f, 0.30f, 0.82f),
		TObjectPtr<UProgressBar>* OutTopOverlayBar = nullptr)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(Height);

		UOverlay* Stack = Tree.ConstructWidget<UOverlay>();

		// Recessed dark-iron trough
		UBorder* Trough = Tree.ConstructWidget<UBorder>();
		const UDAUITheme* Theme = DAUIBuild::GetTheme();
		if (Theme && UDAUITheme::IsSet(Theme->BarBackground))
		{
			Trough->SetBrush(Theme->BarBackground);
			Trough->SetBrushColor(FLinearColor::White);
		}
		else
		{
			FLinearColor Rim = DAUIBuild::AccentColor();
			Rim.A = 0.28f;
			Trough->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.026f, 0.019f, 0.014f, 0.94f), 2.f, Rim, 1.f));
			Trough->SetBrushColor(FLinearColor::White);
		}
		UOverlaySlot* TroughSlot = Stack->AddChildToOverlay(Trough);
		TroughSlot->SetHorizontalAlignment(HAlign_Fill);
		TroughSlot->SetVerticalAlignment(VAlign_Fill);

		// Optional smooth damage / drain ghost trail bar
		if (OutTrailBar)
		{
			UProgressBar* Trail = Tree.ConstructWidget<UProgressBar>();
			Trail->SetPercent(0.f);
			DAUIBuild::StyleBar(Trail, DAUIBuild::EBar::Stamina, TrailColor, false);
			Trail->SetFillColorAndOpacity(TrailColor);
			UOverlaySlot* TrailSlot = Stack->AddChildToOverlay(Trail);
			TrailSlot->SetHorizontalAlignment(HAlign_Fill);
			TrailSlot->SetVerticalAlignment(VAlign_Fill);
			TrailSlot->SetPadding(FMargin(1.5f));
			*OutTrailBar = Trail;
		}

		// Primary enamel gauge fill
		OutMainBar = Tree.ConstructWidget<UProgressBar>();
		OutMainBar->SetPercent(0.f);
		DAUIBuild::StyleBar(OutMainBar, Kind, FallbackFill, false);
		UOverlaySlot* MainSlot = Stack->AddChildToOverlay(OutMainBar);
		MainSlot->SetHorizontalAlignment(HAlign_Fill);
		MainSlot->SetVerticalAlignment(VAlign_Fill);
		MainSlot->SetPadding(FMargin(1.5f));

		// Subtle 25% / 50% / 75% metallic notch ticks
		AddBarTickOverlay(Tree, Stack);

		// Optional thin ward strip across the upper rim of the health bar
		if (OutTopOverlayBar)
		{
			USizeBox* WardHeight = Tree.ConstructWidget<USizeBox>();
			WardHeight->SetHeightOverride(4.f);
			UProgressBar* WardBar = Tree.ConstructWidget<UProgressBar>();
			WardBar->SetPercent(0.f);
			DAUIBuild::StyleBar(WardBar, DAUIBuild::EBar::Shield, FLinearColor(0.38f, 0.70f, 0.98f, 0.95f), false);
			WardHeight->AddChild(WardBar);
			UOverlaySlot* WardSlot = Stack->AddChildToOverlay(WardHeight);
			WardSlot->SetHorizontalAlignment(HAlign_Fill);
			WardSlot->SetVerticalAlignment(VAlign_Top);
			WardSlot->SetPadding(FMargin(1.5f, 1.f, 1.5f, 0.f));
			*OutTopOverlayBar = WardBar;
		}

		Box->AddChild(Stack);
		return Box;
	}

	UHorizontalBox* MakeGaugeLabelRow(UWidgetTree& Tree, const FText& Label, TObjectPtr<UTextBlock>& OutValueText, int32 FontSize = 11)
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		UTextBlock* Title = DAUIBuild::BoldText(Tree, Label, FontSize, DAUIBuild::DimTextColor());
		Row->AddChildToHorizontalBox(Title)->SetVerticalAlignment(VAlign_Bottom);
		Row->AddChildToHorizontalBox(Tree.ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		OutValueText = DAUIBuild::Text(Tree, FText::GetEmpty(), FontSize, DAUIBuild::TextColor());
		Row->AddChildToHorizontalBox(OutValueText)->SetVerticalAlignment(VAlign_Bottom);
		return Row;
	}
}

TSharedRef<SWidget> UDAUIHud::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		const UDAUITheme* Theme = DAUIBuild::GetTheme();
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();

		// Resolve optional BasicRPGUIStarterKit (/Game/_rainstoryRPGUI) sculpted textures & shaders without missing-package warnings.
		UTexture2D* KitOrbBack = DAUIBuild::TryLoadOptionalTexture(TEXT("/Game/_rainstoryRPGUI/UI/V2/Textures/T_Sphere_Background_02"));
		UTexture2D* KitOrbGlass = DAUIBuild::TryLoadOptionalTexture(TEXT("/Game/_rainstoryRPGUI/UI/V2/Textures/T_Sphere_Glass_01"));
		UTexture2D* KitOrbRing = DAUIBuild::TryLoadOptionalTexture(TEXT("/Game/_rainstoryRPGUI/UI/V2/Textures/T_Frame_04"));
		UMaterialInterface* KitOrbMat = DAUIBuild::TryLoadOptionalMaterial(TEXT("/Game/_rainstoryRPGUI/UI/V2/Materials/MI_DA_VitalityOrb"));
		if (!KitOrbMat)
		{
			KitOrbMat = DAUIBuild::TryLoadOptionalMaterial(TEXT("/Game/_rainstoryRPGUI/UI/V2/Materials/M_UI_V3_Orb_01"));
		}
		if (!KitOrbMat && Theme && !Theme->VitalityOrbMaterial.IsNull())
		{
			KitOrbMat = DAUIBuild::TryLoadOptionalMaterial(*Theme->VitalityOrbMaterial.ToSoftObjectPath().GetLongPackageName());
		}

		UTexture2D* KitHexFrame = DAUIBuild::TryLoadOptionalTexture(TEXT("/Game/_rainstoryRPGUI/UI/V1/Textures/T_Hex"));
		UTexture2D* KitHexGlass = DAUIBuild::TryLoadOptionalTexture(TEXT("/Game/_rainstoryRPGUI/UI/V1/Textures/T_Hex_Glass"));
		UTexture2D* KitExpRail = DAUIBuild::TryLoadOptionalTexture(TEXT("/Game/_rainstoryRPGUI/UI/V1/Textures/T_ExpBar"));
		UMaterialInterface* KitCooldownMat = DAUIBuild::TryLoadOptionalMaterial(TEXT("/Game/_rainstoryRPGUI/UI/V1/Materials/M_UI_Cooldown"));
		if (!KitCooldownMat && Theme && !Theme->CooldownSweepMaterial.IsNull())
		{
			KitCooldownMat = DAUIBuild::TryLoadOptionalMaterial(*Theme->CooldownSweepMaterial.ToSoftObjectPath().GetLongPackageName());
		}

		// ============================================================================================================
		// 1. BOTTOM-LEFT VITALITY CLUSTER: Sculpted Alchemical Vitality Orb + Layered Trailing Combat Gauges
		// ============================================================================================================
		UHorizontalBox* VitalsCluster = WidgetTree->ConstructWidget<UHorizontalBox>();

		// 1A. Sculpted 106x106 Vitality Orb
		{
			USizeBox* OrbSize = WidgetTree->ConstructWidget<USizeBox>();
			OrbSize->SetWidthOverride(106.f);
			OrbSize->SetHeightOverride(106.f);
			UOverlay* OrbOverlay = WidgetTree->ConstructWidget<UOverlay>();

			OrbBackImage = WidgetTree->ConstructWidget<UImage>();
			if (KitOrbBack)
			{
				OrbBackImage->SetBrushFromTexture(KitOrbBack);
			}
			else if (Theme && UDAUITheme::IsSet(Theme->OrbBackplate))
			{
				OrbBackImage->SetBrush(Theme->OrbBackplate);
			}
			else
			{
				OrbBackImage->SetColorAndOpacity(FLinearColor(0.03f, 0.02f, 0.018f, 0.92f));
			}
			UOverlaySlot* BackSlot = OrbOverlay->AddChildToOverlay(OrbBackImage);
			BackSlot->SetHorizontalAlignment(HAlign_Fill);
			BackSlot->SetVerticalAlignment(VAlign_Fill);
			BackSlot->SetPadding(FMargin(7.f));

			if (KitOrbMat)
			{
				VitalityOrbMID = UMaterialInstanceDynamic::Create(KitOrbMat, this);
				if (VitalityOrbMID)
				{
					// Grounded DarkAge arterial crimson tuning (overrides neon starter defaults even if using M_UI_V3_Orb_01 directly).
					VitalityOrbMID->SetVectorParameterValue(TEXT("OrbColor"), FLinearColor(0.54f, 0.042f, 0.036f, 1.f));
					VitalityOrbMID->SetScalarParameterValue(TEXT("Color Intensity"), 1.35f);
					VitalityOrbMID->SetScalarParameterValue(TEXT("Percentage"), 1.f);
					VitalityOrbMID->SetScalarParameterValue(TEXT("Noise01 SpeedX"), 0.007f);
					VitalityOrbMID->SetScalarParameterValue(TEXT("Noise01 SpeedY"), 0.026f);
					VitalityOrbMID->SetScalarParameterValue(TEXT("Noise02 SpeedX"), -0.013f);
					VitalityOrbMID->SetScalarParameterValue(TEXT("Noise02 SpeedY"), 0.011f);
					OrbLiquidImage = WidgetTree->ConstructWidget<UImage>();
					OrbLiquidImage->SetBrushFromMaterial(VitalityOrbMID);
					UOverlaySlot* LiqSlot = OrbOverlay->AddChildToOverlay(OrbLiquidImage);
					LiqSlot->SetHorizontalAlignment(HAlign_Fill);
					LiqSlot->SetVerticalAlignment(VAlign_Fill);
					LiqSlot->SetPadding(FMargin(8.f));
				}
			}
			if (!OrbLiquidImage)
			{
				// Clean vertical crimson fill fallback when running without shaders
				OrbFallbackBar = WidgetTree->ConstructWidget<UProgressBar>();
				OrbFallbackBar->SetBarFillType(EProgressBarFillType::BottomToTop);
				OrbFallbackBar->SetPercent(1.f);
				DAUIBuild::StyleBar(OrbFallbackBar, DAUIBuild::EBar::Health, FLinearColor(0.66f, 0.09f, 0.08f, 0.95f), false);
				UOverlaySlot* FbSlot = OrbOverlay->AddChildToOverlay(OrbFallbackBar);
				FbSlot->SetHorizontalAlignment(HAlign_Fill);
				FbSlot->SetVerticalAlignment(VAlign_Fill);
				FbSlot->SetPadding(FMargin(15.f));
			}

			OrbGlassImage = WidgetTree->ConstructWidget<UImage>();
			if (KitOrbGlass)
			{
				OrbGlassImage->SetBrushFromTexture(KitOrbGlass);
				OrbGlassImage->SetColorAndOpacity(FLinearColor(1.f, 0.97f, 0.92f, 0.36f));
			}
			else if (Theme && UDAUITheme::IsSet(Theme->OrbGlass))
			{
				OrbGlassImage->SetBrush(Theme->OrbGlass);
			}
			else
			{
				OrbGlassImage->SetVisibility(ESlateVisibility::Collapsed);
			}
			UOverlaySlot* GlassSlot = OrbOverlay->AddChildToOverlay(OrbGlassImage);
			GlassSlot->SetHorizontalAlignment(HAlign_Fill);
			GlassSlot->SetVerticalAlignment(VAlign_Fill);
			GlassSlot->SetPadding(FMargin(8.f));

			OrbFrameImage = WidgetTree->ConstructWidget<UImage>();
			if (KitOrbRing)
			{
				OrbFrameImage->SetBrushFromTexture(KitOrbRing);
				OrbFrameImage->SetColorAndOpacity(DAUIHudPrivate::WarmBronzeTint);
			}
			else if (Theme && UDAUITheme::IsSet(Theme->OrbFrame))
			{
				OrbFrameImage->SetBrush(Theme->OrbFrame);
			}
			else
			{
				OrbFrameImage->SetVisibility(ESlateVisibility::Collapsed);
			}
			UOverlaySlot* FrameSlot = OrbOverlay->AddChildToOverlay(OrbFrameImage);
			FrameSlot->SetHorizontalAlignment(HAlign_Fill);
			FrameSlot->SetVerticalAlignment(VAlign_Fill);

			// Centered crisp numeric vitality readout inside the orb
			UVerticalBox* OrbReadout = WidgetTree->ConstructWidget<UVerticalBox>();
			OrbValueText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 19, DAUIBuild::TextColor());
			OrbValueText->SetJustification(ETextJustify::Center);
			OrbSubText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 10, DAUIBuild::DimTextColor());
			OrbSubText->SetJustification(ETextJustify::Center);
			OrbReadout->AddChildToVerticalBox(OrbValueText);
			OrbReadout->AddChildToVerticalBox(OrbSubText);
			UOverlaySlot* ReadoutSlot = OrbOverlay->AddChildToOverlay(OrbReadout);
			ReadoutSlot->SetHorizontalAlignment(HAlign_Center);
			ReadoutSlot->SetVerticalAlignment(VAlign_Center);

			OrbSize->AddChild(OrbOverlay);
			UHorizontalBoxSlot* OrbColSlot = VitalsCluster->AddChildToHorizontalBox(OrbSize);
			OrbColSlot->SetVerticalAlignment(VAlign_Bottom);
			OrbColSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		}

		// 1B. Framed Layered Gauges Stack (Health + Ward + Damage Trail, Stamina + Drain Trail, Posture, Shield Wear, Mana, Stance)
		{
			UBorder* GaugeBackplate = WidgetTree->ConstructWidget<UBorder>();
			DAUIBuild::StyleWindow(GaugeBackplate);
			GaugeBackplate->SetPadding(FMargin(12.f, 9.f, 12.f, 9.f));

			UVerticalBox* Vitals = WidgetTree->ConstructWidget<UVerticalBox>();
			constexpr float BarWidth = 276.f;

			Vitals->AddChildToVerticalBox(DAUIHudPrivate::MakeGaugeLabelRow(*WidgetTree, LOCTEXT("LblVitality", "VITALITY"), HealthText, 11))
				->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
			USizeBox* HealthGauge = DAUIHudPrivate::MakeLayeredGauge(
				*WidgetTree, BarWidth, 15.f, DAUIBuild::EBar::Health, FLinearColor(0.76f, 0.13f, 0.11f),
				HealthBar, &HealthTrailBar, FLinearColor(0.95f, 0.62f, 0.26f, 0.85f), &ShieldBar);
			if (ShieldBar)
			{
				ShieldBar->SetVisibility(ESlateVisibility::Collapsed);
			}
			Vitals->AddChildToVerticalBox(HealthGauge)->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));

			Vitals->AddChildToVerticalBox(DAUIHudPrivate::MakeGaugeLabelRow(*WidgetTree, LOCTEXT("LblStamina", "STAMINA"), StaminaText, 10))
				->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
			USizeBox* StaminaGauge = DAUIHudPrivate::MakeLayeredGauge(
				*WidgetTree, BarWidth, 11.f, DAUIBuild::EBar::Stamina, FLinearColor(0.86f, 0.70f, 0.19f),
				StaminaBar, &StaminaTrailBar, FLinearColor(0.96f, 0.88f, 0.58f, 0.70f));
			Vitals->AddChildToVerticalBox(StaminaGauge)->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));

			Vitals->AddChildToVerticalBox(DAUIHudPrivate::MakeGaugeLabelRow(*WidgetTree, LOCTEXT("LblPosture", "POSTURE"), PostureText, 10))
				->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
			USizeBox* PostureGauge = DAUIHudPrivate::MakeLayeredGauge(
				*WidgetTree, BarWidth, 8.f, DAUIBuild::EBar::Posture, FLinearColor(0.90f, 0.52f, 0.16f), PostureBar);
			Vitals->AddChildToVerticalBox(PostureGauge)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

			// Carried shield durability (auto-collapses unless carried/guarding/low per settings)
			UVerticalBox* ShieldBox = WidgetTree->ConstructWidget<UVerticalBox>();
			ShieldDurabilityText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 10);
			ShieldBox->AddChildToVerticalBox(ShieldDurabilityText)->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
			USizeBox* ShieldDurGauge = DAUIHudPrivate::MakeLayeredGauge(
				*WidgetTree, BarWidth, 7.f, DAUIBuild::EBar::Shield, FDACombatHudSettings::Get().ShieldColor, ShieldDurabilityBar);
			ShieldBox->AddChildToVerticalBox(ShieldDurGauge)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
			ShieldBox->SetVisibility(ESlateVisibility::Collapsed);
			ShieldDurabilityRow = ShieldBox;
			Vitals->AddChildToVerticalBox(ShieldBox);

			// Mana gauge (auto-collapses when character has 0 MaxMana)
			UVerticalBox* ManaBox = WidgetTree->ConstructWidget<UVerticalBox>();
			ManaBox->AddChildToVerticalBox(DAUIHudPrivate::MakeGaugeLabelRow(*WidgetTree, LOCTEXT("LblMana", "RESOLVE"), ManaText, 10))
				->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
			USizeBox* ManaGauge = DAUIHudPrivate::MakeLayeredGauge(
				*WidgetTree, BarWidth, 8.f, DAUIBuild::EBar::Mana, FLinearColor(0.38f, 0.34f, 0.86f), ManaBar);
			ManaBox->AddChildToVerticalBox(ManaGauge)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
			ManaBox->SetVisibility(ESlateVisibility::Collapsed);
			ManaRow = ManaBox;
			Vitals->AddChildToVerticalBox(ManaBox);

			// Framed Combat Stance & Dodge Readiness Strip
			CombatStatusPill = WidgetTree->ConstructWidget<UBorder>();
			DAUIBuild::StyleBanner(CombatStatusPill);
			CombatStatusPill->SetPadding(FMargin(8.f, 3.f));
			UHorizontalBox* StatusRow = WidgetTree->ConstructWidget<UHorizontalBox>();
			CombatStatusText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 12);
			StatusRow->AddChildToHorizontalBox(CombatStatusText)->SetVerticalAlignment(VAlign_Center);
			StatusRow->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			DodgeText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 11, DAUIBuild::DimTextColor());
			StatusRow->AddChildToHorizontalBox(DodgeText)->SetVerticalAlignment(VAlign_Center);
			CombatStatusPill->AddChild(StatusRow);
			Vitals->AddChildToVerticalBox(CombatStatusPill)->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));

			// Hidden backup text block kept valid in case external callers inspect it; live counts are shown on the Hex Dock.
			SupplyText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 10, DAUIBuild::DimTextColor());
			SupplyText->SetVisibility(ESlateVisibility::Collapsed);
			Vitals->AddChildToVerticalBox(SupplyText);

			GaugeBackplate->AddChild(Vitals);
			VitalsCluster->AddChildToHorizontalBox(GaugeBackplate)->SetVerticalAlignment(VAlign_Bottom);
		}

		UCanvasPanelSlot* VitalsSlot = Canvas->AddChildToCanvas(VitalsCluster);
		VitalsSlot->SetAnchors(FAnchors(0.f, 1.f, 0.f, 1.f));
		VitalsSlot->SetAlignment(FVector2D(0.f, 1.f));
		VitalsSlot->SetPosition(FVector2D(22.f, -20.f));
		VitalsSlot->SetAutoSize(true);

		// ============================================================================================================
		// 2. BOTTOM-CENTER FORGED-HEX TACTICAL ACTION DOCK (BasicRPGUIStarterKit T_Hex + T_Hex_Glass + M_UI_Cooldown)
		// ============================================================================================================
		{
			HexFrameImages.Reset();
			HexIconImages.Reset();
			HexGlyphTexts.Reset();
			HexCooldownImages.Reset();
			HexCooldownMIDs.Reset();
			HexBadgePills.Reset();
			HexBadgeTexts.Reset();

			UVerticalBox* DockColumn = WidgetTree->ConstructWidget<UVerticalBox>();
			UHorizontalBox* HexRow = WidgetTree->ConstructWidget<UHorizontalBox>();

			struct FHexSpec
			{
				FText Glyph;
				FText KeyLabel;
			};
			const FHexSpec Specs[DAUIHudPrivate::HexCount] = {
				{ LOCTEXT("HexGlyphDodge", "EVADE"),  LOCTEXT("HexKeyDodge", "Alt") },
				{ LOCTEXT("HexGlyphGuard", "GUARD"),  LOCTEXT("HexKeyGuard", "RMB") },
				{ LOCTEXT("HexGlyphBand",  "SALVE"),  LOCTEXT("HexKeyBand",  "X") },
				{ LOCTEXT("HexGlyphPoult", "POULT"),  LOCTEXT("HexKeyPoult", "Bag") },
				{ LOCTEXT("HexGlyphLock",  "FOCUS"),  LOCTEXT("HexKeyLock",  "Tab") },
			};

			for (int32 SlotIdx = 0; SlotIdx < DAUIHudPrivate::HexCount; ++SlotIdx)
			{
				USizeBox* HexSize = WidgetTree->ConstructWidget<USizeBox>();
				HexSize->SetWidthOverride(64.f);
				HexSize->SetHeightOverride(58.f);
				UOverlay* HexStack = WidgetTree->ConstructWidget<UOverlay>();

				// Forged dark-iron hexagon frame
				UImage* HexFrame = WidgetTree->ConstructWidget<UImage>();
				if (KitHexFrame)
				{
					HexFrame->SetBrushFromTexture(KitHexFrame);
					HexFrame->SetColorAndOpacity(DAUIHudPrivate::IdleHexTint);
				}
				else if (Theme && UDAUITheme::IsSet(Theme->HexSlotFrame))
				{
					HexFrame->SetBrush(Theme->HexSlotFrame);
				}
				else
				{
					HexFrame->SetColorAndOpacity(FLinearColor(0.08f, 0.06f, 0.045f, 0.92f));
				}
				UOverlaySlot* HexFrameSlot = HexStack->AddChildToOverlay(HexFrame);
				HexFrameSlot->SetHorizontalAlignment(HAlign_Fill);
				HexFrameSlot->SetVerticalAlignment(VAlign_Fill);
				HexFrameImages.Add(HexFrame);

				// Fallback tactical glyph (shown when no item icon is loaded in this hex)
				UTextBlock* Glyph = DAUIBuild::BoldText(*WidgetTree, Specs[SlotIdx].Glyph, 9, DAUIBuild::DimTextColor());
				Glyph->SetJustification(ETextJustify::Center);
				UOverlaySlot* GlyphSlot = HexStack->AddChildToOverlay(Glyph);
				GlyphSlot->SetHorizontalAlignment(HAlign_Center);
				GlyphSlot->SetVerticalAlignment(VAlign_Center);
				GlyphSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
				HexGlyphTexts.Add(Glyph);

				// Item / equipment icon
				UImage* Icon = WidgetTree->ConstructWidget<UImage>();
				Icon->SetDesiredSizeOverride(FVector2D(28.f, 28.f));
				Icon->SetVisibility(ESlateVisibility::Collapsed);
				UOverlaySlot* IconSlot = HexStack->AddChildToOverlay(Icon);
				IconSlot->SetHorizontalAlignment(HAlign_Center);
				IconSlot->SetVerticalAlignment(VAlign_Center);
				IconSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
				HexIconImages.Add(Icon);

				// Radial M_UI_Cooldown sweep overlay
				UImage* CooldownImg = WidgetTree->ConstructWidget<UImage>();
				UMaterialInstanceDynamic* CooldownMID = nullptr;
				if (KitCooldownMat)
				{
					CooldownMID = UMaterialInstanceDynamic::Create(KitCooldownMat, this);
					if (CooldownMID)
					{
						CooldownMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.015f, 0.01f, 0.76f));
						CooldownMID->SetScalarParameterValue(TEXT("Percent"), 0.f);
						CooldownImg->SetBrushFromMaterial(CooldownMID);
					}
				}
				CooldownImg->SetVisibility(ESlateVisibility::Collapsed);
				UOverlaySlot* CdSlot = HexStack->AddChildToOverlay(CooldownImg);
				CdSlot->SetHorizontalAlignment(HAlign_Fill);
				CdSlot->SetVerticalAlignment(VAlign_Fill);
				CdSlot->SetPadding(FMargin(8.f, 6.f));
				HexCooldownImages.Add(CooldownImg);
				HexCooldownMIDs.Add(CooldownMID);

				// Specular glass bevel overlay
				if (KitHexGlass || (Theme && UDAUITheme::IsSet(Theme->HexSlotGlass)))
				{
					UImage* HexGlass = WidgetTree->ConstructWidget<UImage>();
					if (KitHexGlass)
					{
						HexGlass->SetBrushFromTexture(KitHexGlass);
						HexGlass->SetColorAndOpacity(FLinearColor(1.f, 0.97f, 0.90f, 0.24f));
					}
					else
					{
						HexGlass->SetBrush(Theme->HexSlotGlass);
					}
					HexGlass->SetVisibility(ESlateVisibility::HitTestInvisible);
					UOverlaySlot* GlassHexSlot = HexStack->AddChildToOverlay(HexGlass);
					GlassHexSlot->SetHorizontalAlignment(HAlign_Fill);
					GlassHexSlot->SetVerticalAlignment(VAlign_Fill);
					GlassHexSlot->SetPadding(FMargin(6.f, 5.f));
				}

				// Top-right stack count / durability % badge
				UBorder* BadgePill = WidgetTree->ConstructWidget<UBorder>();
				FLinearColor BadgeRim = DAUIBuild::AccentColor();
				BadgeRim.A = 0.55f;
				BadgePill->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.035f, 0.025f, 0.018f, 0.94f), 3.f, BadgeRim, 1.f));
				BadgePill->SetPadding(FMargin(4.f, 0.5f));
				UTextBlock* BadgeText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 9, DAUIBuild::TextColor());
				BadgePill->AddChild(BadgeText);
				BadgePill->SetVisibility(ESlateVisibility::Collapsed);
				UOverlaySlot* BadgeSlot = HexStack->AddChildToOverlay(BadgePill);
				BadgeSlot->SetHorizontalAlignment(HAlign_Right);
				BadgeSlot->SetVerticalAlignment(VAlign_Top);
				BadgeSlot->SetPadding(FMargin(0.f, 1.f, 2.f, 0.f));
				HexBadgePills.Add(BadgePill);
				HexBadgeTexts.Add(BadgeText);

				// Bottom-center miniature gold keycap
				UTextBlock* OutKeyLbl = nullptr;
				UBorder* MiniCap = DAUIBuild::KeyCap(*WidgetTree, Specs[SlotIdx].KeyLabel, OutKeyLbl, 8);
				MiniCap->SetPadding(FMargin(4.f, 0.5f));
				UOverlaySlot* KeySlot = HexStack->AddChildToOverlay(MiniCap);
				KeySlot->SetHorizontalAlignment(HAlign_Center);
				KeySlot->SetVerticalAlignment(VAlign_Bottom);
				KeySlot->SetPadding(FMargin(0.f, 0.f, 0.f, -2.f));

				HexSize->AddChild(HexStack);
				HexRow->AddChildToHorizontalBox(HexSize)->SetPadding(FMargin(3.f, 0.f));
			}

			DockColumn->AddChildToVerticalBox(HexRow)->SetHorizontalAlignment(HAlign_Center);

			// Forged metallic trim rail beneath the hex slots (T_ExpBar from BasicRPGUIStarterKit or gold rule fallback)
			if (KitExpRail)
			{
				USizeBox* RailSize = WidgetTree->ConstructWidget<USizeBox>();
				RailSize->SetWidthOverride(348.f);
				RailSize->SetHeightOverride(5.f);
				UImage* RailImg = WidgetTree->ConstructWidget<UImage>();
				RailImg->SetBrushFromTexture(KitExpRail);
				RailImg->SetColorAndOpacity(FLinearColor(0.85f, 0.68f, 0.34f, 0.80f));
				RailSize->AddChild(RailImg);
				DockColumn->AddChildToVerticalBox(RailSize)->SetPadding(FMargin(0.f, 5.f, 0.f, 0.f));
			}
			else
			{
				DockColumn->AddChildToVerticalBox(DAUIBuild::Divider(*WidgetTree, 1.5f))->SetPadding(FMargin(8.f, 5.f, 8.f, 0.f));
			}

			UCanvasPanelSlot* DockSlot = Canvas->AddChildToCanvas(DockColumn);
			DockSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
			DockSlot->SetAlignment(FVector2D(0.5f, 1.f));
			DockSlot->SetPosition(FVector2D(0.f, -14.f));
			DockSlot->SetAutoSize(true);
		}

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

		// ============================================================================================================
		// 3. TOP-CENTER WORLD CHRONICLE PLAQUE & BOSS / LOCK-ON TARGET PLATE
		// ============================================================================================================
		{
			UBorder* ClockPlaque = WidgetTree->ConstructWidget<UBorder>();
			DAUIBuild::StyleBanner(ClockPlaque);
			ClockPlaque->SetPadding(FMargin(22.f, 5.f));
			WorldClockText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 14, DAUIBuild::AccentColor());
			WorldClockText->SetJustification(ETextJustify::Center);
			ClockPlaque->AddChild(WorldClockText);
			UCanvasPanelSlot* ClockSlot = Canvas->AddChildToCanvas(ClockPlaque);
			ClockSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
			ClockSlot->SetAlignment(FVector2D(0.5f, 0.f));
			ClockSlot->SetPosition(FVector2D(0.f, 12.f));
			ClockSlot->SetAutoSize(true);
		}

		{
			UBorder* LockOnPlaque = WidgetTree->ConstructWidget<UBorder>();
			DAUIBuild::StyleBanner(LockOnPlaque);
			LockOnPlaque->SetPadding(FMargin(18.f, 7.f));
			UVerticalBox* TargetCol = WidgetTree->ConstructWidget<UVerticalBox>();

			UHorizontalBox* TargetHeader = WidgetTree->ConstructWidget<UHorizontalBox>();
			LockOnNameText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 14, DAUIBuild::AccentColor());
			TargetHeader->AddChildToHorizontalBox(LockOnNameText)->SetVerticalAlignment(VAlign_Bottom);
			TargetHeader->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			LockOnHpText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 11, DAUIBuild::DimTextColor());
			TargetHeader->AddChildToHorizontalBox(LockOnHpText)->SetVerticalAlignment(VAlign_Bottom);
			TargetCol->AddChildToVerticalBox(TargetHeader)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));

			USizeBox* TargetGauge = DAUIHudPrivate::MakeLayeredGauge(
				*WidgetTree, 300.f, 11.f, DAUIBuild::EBar::Health, FLinearColor(0.84f, 0.16f, 0.13f),
				LockOnHealthBar, &LockOnTrailBar, FLinearColor(0.96f, 0.64f, 0.28f, 0.85f));
			TargetCol->AddChildToVerticalBox(TargetGauge);

			LockOnPlaque->AddChild(TargetCol);
			LockOnPlaque->SetVisibility(ESlateVisibility::Collapsed);
			LockOnBox = LockOnPlaque;
			UCanvasPanelSlot* LockOnSlot = Canvas->AddChildToCanvas(LockOnPlaque);
			LockOnSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
			LockOnSlot->SetAlignment(FVector2D(0.5f, 0.f));
			LockOnSlot->SetPosition(FVector2D(0.f, 48.f));
			LockOnSlot->SetAutoSize(true);
		}

		// Toast banner, lower-centre above the tactical hex dock, framed with gold-ruled banner plaque.
		ToastText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 16, DAUIBuild::AccentColor());
		ToastText->SetJustification(ETextJustify::Center);
		UBorder* ToastPill = WidgetTree->ConstructWidget<UBorder>();
		DAUIBuild::StyleBanner(ToastPill);
		ToastPill->SetPadding(FMargin(24.f, 9.f));
		ToastPill->AddChild(ToastText);
		ToastPill->SetVisibility(ESlateVisibility::Collapsed);
		ToastBox = ToastPill;
		UCanvasPanelSlot* ToastSlot = Canvas->AddChildToCanvas(ToastPill);
		ToastSlot->SetAnchors(FAnchors(0.5f, 0.78f, 0.5f, 0.78f));
		ToastSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ToastSlot->SetAutoSize(true);

		// First-time guide hint, upper middle, below discovery banner.
		UBorder* HintPill = WidgetTree->ConstructWidget<UBorder>();
		DAUIBuild::StyleBanner(HintPill);
		HintPill->SetPadding(FMargin(18.f, 8.f, 12.f, 8.f));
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

		// Subtle attack legend, bottom right.
		ControlsText = DAUIBuild::Text(*WidgetTree,
			LOCTEXT("ControlsLegend", "LMB Light  \u2022  MMB Heavy  \u2022  RMB Guard / Parry"),
			11, DAUIBuild::DimTextColor());
		ControlsText->SetRenderOpacity(0.76f);
		UCanvasPanelSlot* ControlsSlot = Canvas->AddChildToCanvas(ControlsText);
		ControlsSlot->SetAnchors(FAnchors(1.f, 1.f, 1.f, 1.f));
		ControlsSlot->SetAlignment(FVector2D(1.f, 1.f));
		ControlsSlot->SetPosition(FVector2D(-24.f, -18.f));
		ControlsSlot->SetAutoSize(true);

		// Interaction prompt, below crosshair: gold keycap + action label on an ornate banner pill.
		UBorder* PromptPill = WidgetTree->ConstructWidget<UBorder>();
		DAUIBuild::StyleBanner(PromptPill);
		PromptPill->SetPadding(FMargin(14.f, 7.f, 18.f, 7.f));
		UHorizontalBox* PromptRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		UTextBlock* KeyLabel = nullptr;
		UBorder* Cap = DAUIBuild::KeyCap(*WidgetTree, FText::GetEmpty(), KeyLabel, 14);
		PromptKeyText = KeyLabel;
		PromptKeyCap = Cap;
		PromptRow->AddChildToHorizontalBox(Cap)->SetVerticalAlignment(VAlign_Center);
		PromptText = DAUIBuild::BoldText(*WidgetTree, FText::GetEmpty(), 16);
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

		// Quest tracker ("Work in hand"), right edge, framed in ornate 9-slice dark-iron chrome.
		{
			UBorder* TrackerPanel = WidgetTree->ConstructWidget<UBorder>();
			DAUIBuild::StyleWindow(TrackerPanel);
			TrackerPanel->SetRenderOpacity(0.90f);
			TrackerPanel->SetPadding(FMargin(14.f, 10.f));
			UVerticalBox* TrackerColumn = WidgetTree->ConstructWidget<UVerticalBox>();
			TrackerTitle = DAUIBuild::BoldText(*WidgetTree, LOCTEXT("TrackerTitle", "Work in hand"), 13, DAUIBuild::AccentColor());
			TrackerColumn->AddChildToVerticalBox(TrackerTitle);
			TrackerColumn->AddChildToVerticalBox(DAUIBuild::Divider(*WidgetTree))->SetPadding(FMargin(0.f, 4.f, 0.f, 6.f));
			TrackerList = WidgetTree->ConstructWidget<UVerticalBox>();
			TrackerColumn->AddChildToVerticalBox(TrackerList);
			USizeBox* TrackerWidth = WidgetTree->ConstructWidget<USizeBox>();
			TrackerWidth->SetWidthOverride(268.f);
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

		// Minimap, in a corner the player picks (top right by default).
		if (GetDefault<UDAUIMinimapSettings>()->bEnabled)
		{
			Minimap = CreateWidget<UDAUIMinimap>(this, UDAUIMinimap::StaticClass());
			if (Minimap)
			{
				Canvas->AddChildToCanvas(Minimap);
			}
		}

		// Escort line, top centre, below the clock and the lock-on banner.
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

		// Party frame, top left.
		const TSoftClassPtr<UDAUIPartyFrame>& FrameClassRef = GetDefault<UDAUISettings>()->PartyFrameClass;
		TSubclassOf<UDAUIPartyFrame> FrameClass = FrameClassRef.IsNull() ? nullptr : FrameClassRef.LoadSynchronous();
		PartyFrame = WidgetTree->ConstructWidget<UDAUIPartyFrame>(FrameClass ? FrameClass.Get() : UDAUIPartyFrame::StaticClass());
		if (PartyFrame)
		{
			UCanvasPanelSlot* PartySlot = Canvas->AddChildToCanvas(PartyFrame);
			PartySlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
			PartySlot->SetAlignment(FVector2D(0.f, 0.f));
			PartySlot->SetPosition(FVector2D(24.f, 88.f));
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
	Log.RemoveAll([](const FDAQuestView& Q) { return !DAUIQuestLogic::CanAbandon(Q); });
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
	if (!ShieldDurabilityBar || !ShieldDurabilityText || !ShieldDurabilityRow)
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

	ShieldDurabilityRow->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	ShieldDurabilityText->SetVisibility(bShow && Settings.bShowShieldNumbers ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow)
	{
		return;
	}
	ShieldDurabilityBar->SetPercent(DAUIHudLogic::Fraction(static_cast<float>(Durability), static_cast<float>(MaxDurability)));
	ShieldDurabilityBar->SetFillColorAndOpacity(bLow ? Settings.ShieldLowColor : Settings.ShieldColor);
	const FText Name = DAUILoopText::ItemName(this, Equipment->GetEquippedItem(ShieldSlot));
	ShieldDurabilityText->SetText(Durability > 0
		? FText::Format(LOCTEXT("ShieldDurability", "{0}  {1} / {2}"), Name, FText::AsNumber(Durability), FText::AsNumber(MaxDurability))
		: FText::Format(LOCTEXT("ShieldBroken", "{0} - broken"), Name));
	ShieldDurabilityText->SetColorAndOpacity(FSlateColor(bLow ? Settings.ShieldLowColor : DAUIBuild::TextColor()));
}

void UDAUIHud::UpdateTacticalHexDock(
	const ADAPlayerState& PlayerState,
	const UAbilitySystemComponent& AbilitySystem,
	DAUIHudLogic::EDodgeState DodgeState,
	float DodgeCooldownRemaining,
	bool bHasLockOn)
{
	if (HexFrameImages.Num() < DAUIHudPrivate::HexCount)
	{
		return;
	}

	auto SetHexBadge = [&](int32 Idx, const FText& Text, const FLinearColor& TextCol, bool bVisible)
	{
		if (HexBadgePills.IsValidIndex(Idx) && HexBadgePills[Idx] && HexBadgeTexts.IsValidIndex(Idx) && HexBadgeTexts[Idx])
		{
			HexBadgePills[Idx]->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			if (bVisible)
			{
				HexBadgeTexts[Idx]->SetText(Text);
				HexBadgeTexts[Idx]->SetColorAndOpacity(FSlateColor(TextCol));
			}
		}
	};

	// Load static catalog icons for Bandage and Poultice once the item catalog is available.
	if (!bStaticHexIconsLoaded)
	{
		DAUIBuild::SetItemIcon(HexIconImages[DAUIHudPrivate::HexBandage], this, FName(TEXT("Item_Bandage")), 28.f);
		DAUIBuild::SetItemIcon(HexIconImages[DAUIHudPrivate::HexPoultice], this, FName(TEXT("Item_HealingPoultice")), 28.f);
		const bool bHasBandIcon = HexIconImages[DAUIHudPrivate::HexBandage]->GetVisibility() != ESlateVisibility::Collapsed;
		const bool bHasPoultIcon = HexIconImages[DAUIHudPrivate::HexPoultice]->GetVisibility() != ESlateVisibility::Collapsed;
		HexGlyphTexts[DAUIHudPrivate::HexBandage]->SetVisibility(bHasBandIcon ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		HexGlyphTexts[DAUIHudPrivate::HexPoultice]->SetVisibility(bHasPoultIcon ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		bStaticHexIconsLoaded = bHasBandIcon || bHasPoultIcon;
	}

	// Slot 0: Dodge ([Alt]) + radial M_UI_Cooldown sweep
	{
		const float Sweep = DAUIHudLogic::ComputeCooldownSweep(DodgeCooldownRemaining, DodgePeakCooldown);
		UImage* CdImg = HexCooldownImages[DAUIHudPrivate::HexDodge];
		UMaterialInstanceDynamic* CdMID = HexCooldownMIDs[DAUIHudPrivate::HexDodge];
		if (CdImg)
		{
			if (Sweep > 0.01f && CdMID)
			{
				CdMID->SetScalarParameterValue(TEXT("Percent"), Sweep);
				CdImg->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
			else
			{
				CdImg->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		FLinearColor FrameTint = DAUIHudPrivate::IdleHexTint;
		if (DodgeState == DAUIHudLogic::EDodgeState::Invulnerable)
		{
			FrameTint = FLinearColor(1.f, 0.84f, 0.36f, 1.f);
		}
		else if (DodgeState == DAUIHudLogic::EDodgeState::Cooldown)
		{
			FrameTint = DAUIHudPrivate::DimHexTint;
		}
		HexFrameImages[DAUIHudPrivate::HexDodge]->SetColorAndOpacity(FrameTint);
		HexGlyphTexts[DAUIHudPrivate::HexDodge]->SetColorAndOpacity(FSlateColor(
			DodgeState == DAUIHudLogic::EDodgeState::Invulnerable ? DAUIBuild::AccentColor() : DAUIBuild::TextColor()));
	}

	// Slot 1: Guard / Parry ([RMB]) + equipped shield icon & durability %
	{
		const UDAEquipmentComponent* Equipment = PlayerState.GetEquipmentComponent();
		const int32 ShieldSlot = Equipment ? Equipment->GetShieldSlot() : INDEX_NONE;
		const FName ShieldId = ShieldSlot == INDEX_NONE ? NAME_None : Equipment->GetEquippedItem(ShieldSlot);
		if (ShieldId != CachedShieldIconId)
		{
			CachedShieldIconId = ShieldId;
			DAUIBuild::SetItemIcon(HexIconImages[DAUIHudPrivate::HexGuard], this, ShieldId, 28.f);
		}
		const bool bHasShieldIcon = HexIconImages[DAUIHudPrivate::HexGuard]->GetVisibility() != ESlateVisibility::Collapsed;
		HexGlyphTexts[DAUIHudPrivate::HexGuard]->SetVisibility(bHasShieldIcon ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

		const bool bParry = AbilitySystem.HasMatchingGameplayTag(DAGameplayTags::State_Parrying);
		const bool bBlock = AbilitySystem.HasMatchingGameplayTag(DAGameplayTags::State_Blocking);
		const bool bGuardBroken = AbilitySystem.HasMatchingGameplayTag(DAGameplayTags::State_GuardBroken);

		FLinearColor GuardTint = DAUIHudPrivate::IdleHexTint;
		if (bGuardBroken) { GuardTint = DAUIBuild::BadColor(); }
		else if (bParry) { GuardTint = FLinearColor(1.f, 0.86f, 0.32f, 1.f); }
		else if (bBlock) { GuardTint = FLinearColor(0.50f, 0.78f, 1.f, 1.f); }
		HexFrameImages[DAUIHudPrivate::HexGuard]->SetColorAndOpacity(GuardTint);

		const int32 MaxDur = ShieldSlot == INDEX_NONE ? 0 : Equipment->GetSlotMaxDurability(ShieldSlot);
		const int32 Dur = ShieldSlot == INDEX_NONE ? 0 : Equipment->GetSlotDurability(ShieldSlot);
		if (MaxDur > 0)
		{
			const int32 Pct = FMath::RoundToInt(DAUIHudLogic::Fraction(static_cast<float>(Dur), static_cast<float>(MaxDur)) * 100.f);
			const bool bLow = DAUIHudLogic::IsShieldLow(Dur, MaxDur, FDACombatHudSettings::Get().ShieldLowFraction);
			SetHexBadge(DAUIHudPrivate::HexGuard, FText::FromString(FString::Printf(TEXT("%d%%"), Pct)),
				bLow ? DAUIBuild::BadColor() : DAUIBuild::TextColor(), true);
		}
		else
		{
			SetHexBadge(DAUIHudPrivate::HexGuard, FText::GetEmpty(), DAUIBuild::TextColor(), false);
		}
	}

	// Slots 2 & 3: Bandage ([X]) & Healing Poultice
	{
		const UDAInventoryComponent* Inv = PlayerState.GetInventoryComponent();
		const int32 Bandages = Inv ? Inv->CountItem(FName(TEXT("Item_Bandage"))) : 0;
		const int32 Poultices = Inv ? Inv->CountItem(FName(TEXT("Item_HealingPoultice"))) : 0;
		const bool bHealing = AbilitySystem.HasMatchingGameplayTag(DAGameplayTags::State_Healing);

		if (SupplyText)
		{
			SupplyText->SetText(FText::FromString(FString::Printf(TEXT("[X] Bandages: %d  |  Poultices: %d"), Bandages, Poultices)));
		}

		HexFrameImages[DAUIHudPrivate::HexBandage]->SetColorAndOpacity(
			bHealing ? DAUIBuild::GoodColor() : (Bandages > 0 ? DAUIHudPrivate::IdleHexTint : DAUIHudPrivate::DimHexTint));
		HexIconImages[DAUIHudPrivate::HexBandage]->SetRenderOpacity(Bandages > 0 ? 1.f : 0.38f);
		SetHexBadge(DAUIHudPrivate::HexBandage, FText::AsNumber(Bandages),
			Bandages > 0 ? DAUIBuild::TextColor() : DAUIBuild::DimTextColor(), true);

		HexFrameImages[DAUIHudPrivate::HexPoultice]->SetColorAndOpacity(
			Poultices > 0 ? DAUIHudPrivate::IdleHexTint : DAUIHudPrivate::DimHexTint);
		HexIconImages[DAUIHudPrivate::HexPoultice]->SetRenderOpacity(Poultices > 0 ? 1.f : 0.38f);
		SetHexBadge(DAUIHudPrivate::HexPoultice, FText::AsNumber(Poultices),
			Poultices > 0 ? DAUIBuild::TextColor() : DAUIBuild::DimTextColor(), true);
	}

	// Slot 4: Lock-On ([Tab])
	{
		HexFrameImages[DAUIHudPrivate::HexLockOn]->SetColorAndOpacity(
			bHasLockOn ? FLinearColor(0.96f, 0.78f, 0.32f, 1.f) : DAUIHudPrivate::IdleHexTint);
		HexGlyphTexts[DAUIHudPrivate::HexLockOn]->SetColorAndOpacity(FSlateColor(
			bHasLockOn ? DAUIBuild::AccentColor() : DAUIBuild::DimTextColor()));
	}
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
	HudElapsedSeconds += FMath::Max(0.f, InDeltaTime);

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

	bool bHasLockOn = false;
	if (const APlayerController* PC = GetOwningPlayer())
	{
		if (LockOnBox)
		{
			const APawn* Pawn = PC->GetPawn();
			const UDALockOnComponent* LockOn = Pawn ? Pawn->FindComponentByClass<UDALockOnComponent>() : nullptr;
			AActor* Target = LockOn ? LockOn->GetLockedTarget() : nullptr;
			if (Target)
			{
				bHasLockOn = true;
				LockOnBox->SetVisibility(ESlateVisibility::HitTestInvisible);
				LockOnNameText->SetText(FText::FromString(DAUIHudLogic::CleanTargetDisplayName(Target->GetName())));
				if (const UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target))
				{
					bool bTargetAttr = false;
					const float TargetHP = TargetASC->GetGameplayAttributeValue(UDAAttributeSet::GetHealthAttribute(), bTargetAttr);
					const float TargetMaxHP = TargetASC->GetGameplayAttributeValue(UDAAttributeSet::GetMaxHealthAttribute(), bTargetAttr);
					const float TargetFrac = DAUIHudLogic::Fraction(TargetHP, TargetMaxHP);
					if (LastLockOnTarget.Get() != Target)
					{
						LastLockOnTarget = Target;
						LockOnTrailState.Trail = TargetFrac;
						LockOnTrailState.LastTarget = TargetFrac;
						LockOnTrailState.HoldRemaining = 0.f;
					}
					LockOnHealthBar->SetPercent(TargetFrac);
					if (LockOnTrailBar)
					{
						LockOnTrailBar->SetPercent(DAUIHudLogic::StepTrailingBar(LockOnTrailState, TargetFrac, InDeltaTime));
					}
					if (LockOnHpText)
					{
						LockOnHpText->SetText(FText::Format(LOCTEXT("TargetHpFmt", "{0} / {1}"),
							FText::AsNumber(FMath::CeilToInt(TargetHP)), FText::AsNumber(FMath::CeilToInt(TargetMaxHP))));
					}
				}
			}
			else
			{
				LastLockOnTarget.Reset();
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

	const float HealthFrac = DAUIHudLogic::Fraction(Health, MaxHealth);
	const float StaminaFrac = DAUIHudLogic::Fraction(Stamina, MaxStamina);
	const float PostureFrac = DAUIHudLogic::Fraction(Posture, MaxPosture);
	const float ShieldFrac = DAUIHudLogic::Fraction(Shield, MaxShield);
	const float LowPulse = DAUIHudLogic::ComputeLowHealthPulse(HealthFrac, HudElapsedSeconds);

	// Update Sculpted Liquid Vitality Orb
	if (VitalityOrbMID)
	{
		VitalityOrbMID->SetScalarParameterValue(TEXT("Percentage"), HealthFrac);
		VitalityOrbMID->SetScalarParameterValue(TEXT("Color Intensity"), 1.35f + LowPulse * 1.10f);
		const FLinearColor BaseBlood(0.54f, 0.042f, 0.036f, 1.f);
		const FLinearColor PulseBlood(0.88f, 0.09f, 0.05f, 1.f);
		VitalityOrbMID->SetVectorParameterValue(TEXT("OrbColor"), FMath::Lerp(BaseBlood, PulseBlood, LowPulse));
	}
	if (OrbFallbackBar)
	{
		OrbFallbackBar->SetPercent(HealthFrac);
	}
	if (OrbFrameImage)
	{
		FLinearColor BezelTint = DAUIHudPrivate::WarmBronzeTint;
		if (LowPulse > 0.01f)
		{
			BezelTint = FMath::Lerp(DAUIHudPrivate::WarmBronzeTint, FLinearColor(1.f, 0.35f, 0.28f, 1.f), LowPulse * 0.75f);
		}
		else if (Shield > 0.5f)
		{
			BezelTint = FLinearColor(0.76f, 0.88f, 1.f, 1.f);
		}
		OrbFrameImage->SetColorAndOpacity(BezelTint);
	}
	if (OrbValueText)
	{
		OrbValueText->SetText(FText::AsNumber(FMath::CeilToInt(Health)));
		OrbValueText->SetColorAndOpacity(FSlateColor(LowPulse > 0.1f ? FLinearColor(1.f, 0.52f, 0.45f, 1.f) : DAUIBuild::TextColor()));
	}
	if (OrbSubText)
	{
		OrbSubText->SetText(Shield > 0.5f
			? FText::Format(LOCTEXT("OrbWardSub", "+{0} ward"), FText::AsNumber(FMath::CeilToInt(Shield)))
			: FText::Format(LOCTEXT("OrbMaxSub", "/ {0}"), FText::AsNumber(FMath::CeilToInt(MaxHealth))));
		OrbSubText->SetColorAndOpacity(FSlateColor(Shield > 0.5f ? FLinearColor(0.55f, 0.82f, 1.f, 1.f) : DAUIBuild::DimTextColor()));
	}

	// Update Layered Gauges & Smooth Ghost Trails
	HealthBar->SetPercent(HealthFrac);
	if (HealthTrailBar)
	{
		HealthTrailBar->SetPercent(DAUIHudLogic::StepTrailingBar(HealthTrailState, HealthFrac, InDeltaTime));
	}
	HealthText->SetText(FText::Format(LOCTEXT("HealthNum", "{0} / {1}"),
		FText::AsNumber(FMath::CeilToInt(Health)), FText::AsNumber(FMath::CeilToInt(MaxHealth))));

	if (ShieldBar)
	{
		ShieldBar->SetVisibility(MaxShield > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		ShieldBar->SetPercent(ShieldFrac);
	}

	StaminaBar->SetPercent(StaminaFrac);
	if (StaminaTrailBar)
	{
		StaminaTrailBar->SetPercent(DAUIHudLogic::StepTrailingBar(StaminaTrailState, StaminaFrac, InDeltaTime, 0.18f, 0.90f));
	}
	StaminaText->SetText(FText::Format(LOCTEXT("StaminaNum", "{0} / {1}"),
		FText::AsNumber(FMath::FloorToInt(Stamina)), FText::AsNumber(FMath::FloorToInt(MaxStamina))));

	if (PostureBar && PostureText)
	{
		PostureBar->SetPercent(PostureFrac);
		PostureText->SetText(FText::Format(LOCTEXT("PostureNum", "{0} / {1}"),
			FText::AsNumber(FMath::FloorToInt(Posture)), FText::AsNumber(FMath::FloorToInt(MaxPosture))));
		PostureText->SetColorAndOpacity(FSlateColor(PostureFrac < 0.30f ? DAUIBuild::BadColor() : DAUIBuild::TextColor()));
	}

	UpdateShieldDurability(*PS, *ASC);

	if (ManaRow && ManaBar)
	{
		const bool bShowMana = MaxMana > 0.f;
		ManaRow->SetVisibility(bShowMana ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bShowMana)
		{
			ManaBar->SetPercent(DAUIHudLogic::Fraction(Mana, MaxMana));
			if (ManaText)
			{
				ManaText->SetText(FText::Format(LOCTEXT("ManaNum", "{0} / {1}"),
					FText::AsNumber(FMath::FloorToInt(Mana)), FText::AsNumber(FMath::FloorToInt(MaxMana))));
			}
		}
	}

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

	const UDAAbilitySystemComponent* DodgeASC = Cast<UDAAbilitySystemComponent>(ASC);
	const float DodgeCooldownRemaining = DodgeASC ? DodgeASC->GetDodgeCooldownRemaining() : 0.f;
	const DAUIHudLogic::EDodgeState Dodge = DAUIHudLogic::ResolveDodgeState(
		ASC->HasMatchingGameplayTag(DAGameplayTags::State_Invulnerable),
		ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dodging),
		DodgeCooldownRemaining);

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
		DodgeText->SetText(FText::FromString(FString::Printf(TEXT("Footing %.1fs"), DodgeCooldownRemaining)));
		DodgeText->SetColorAndOpacity(FSlateColor(DAUIBuild::DimTextColor()));
		break;
	default:
		DodgeText->SetText(LOCTEXT("DodgeReady", "Evade ready"));
		DodgeText->SetColorAndOpacity(FSlateColor(DAUIBuild::DimTextColor()));
		break;
	}

	UpdateTacticalHexDock(*PS, *ASC, Dodge, DodgeCooldownRemaining, bHasLockOn);
}

#undef LOCTEXT_NAMESPACE
