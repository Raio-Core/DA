// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIHud.h"

#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "DAUIHudLogic.h"
#include "DAUIMapLogic.h"
#include "DAUIMinimap.h"
#include "DAUIMinimapSettings.h"
#include "DAUIPartyFrame.h"
#include "DAUISettings.h"
#include "GameFramework/PlayerController.h"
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
		ManaBar = MakeBar(*WidgetTree, Vitals, 320.f, 8.f, DAUIBuild::EBar::Mana, FLinearColor(0.4f, 0.35f, 0.85f));
		ManaBar->SetVisibility(ESlateVisibility::Collapsed);
		DodgeText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 14);
		Vitals->AddChildToVerticalBox(DodgeText);

		UCanvasPanelSlot* VitalsSlot = Canvas->AddChildToCanvas(Vitals);
		VitalsSlot->SetAnchors(FAnchors(0.f, 1.f, 0.f, 1.f));
		VitalsSlot->SetAlignment(FVector2D(0.f, 1.f));
		VitalsSlot->SetPosition(FVector2D(24.f, -24.f));
		VitalsSlot->SetAutoSize(true);

		// Compass, top centre.
		CompassText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 18, DAUIBuild::AccentColor());
		UCanvasPanelSlot* CompassSlot = Canvas->AddChildToCanvas(CompassText);
		CompassSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
		CompassSlot->SetAlignment(FVector2D(0.5f, 0.f));
		CompassSlot->SetPosition(FVector2D(0.f, 16.f));
		CompassSlot->SetAutoSize(true);

		// Interaction prompt, just below the centre of the screen.
		PromptText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 20, DAUIBuild::AccentColor());
		PromptText->SetJustification(ETextJustify::Center);
		UCanvasPanelSlot* PromptSlot = Canvas->AddChildToCanvas(PromptText);
		PromptSlot->SetAnchors(FAnchors(0.5f, 0.6f, 0.5f, 0.6f));
		PromptSlot->SetAlignment(FVector2D(0.5f, 0.f));
		PromptSlot->SetAutoSize(true);

		// Minimap, in a corner the player picks (top right by default). It places its own slot from the saved layout.
		if (GetDefault<UDAUIMinimapSettings>()->bEnabled)
		{
			Minimap = CreateWidget<UDAUIMinimap>(this, UDAUIMinimap::StaticClass());
			if (Minimap)
			{
				Canvas->AddChildToCanvas(Minimap);
			}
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

void UDAUIHud::SetInteractionPrompt(const FText& Prompt)
{
	if (PromptText)
	{
		PromptText->SetText(Prompt);
		PromptText->SetVisibility(Prompt.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void UDAUIHud::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (const APlayerController* PC = GetOwningPlayer())
	{
		const float Heading = DAUIMapLogic::HeadingDegrees(PC->GetControlRotation().Yaw);
		CompassText->SetText(FText::FromString(FString::Printf(TEXT("%s  %03d"), DAUIMapLogic::HeadingLabel(Heading), FMath::RoundToInt(Heading) % 360)));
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
	const float Mana = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetManaAttribute(), bFound);
	const float MaxMana = ASC->GetGameplayAttributeValue(UDAAttributeSet::GetMaxManaAttribute(), bFound);

	HealthBar->SetPercent(DAUIHudLogic::Fraction(Health, MaxHealth));
	HealthText->SetText(FText::Format(LOCTEXT("Health", "Health {0} / {1}"), FText::AsNumber(FMath::CeilToInt(Health)), FText::AsNumber(FMath::CeilToInt(MaxHealth))));
	ShieldBar->SetVisibility(MaxShield > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	ShieldBar->SetPercent(DAUIHudLogic::Fraction(Shield, MaxShield));
	StaminaBar->SetPercent(DAUIHudLogic::Fraction(Stamina, MaxStamina));
	StaminaText->SetText(FText::Format(LOCTEXT("Stamina", "Stamina {0} / {1}"), FText::AsNumber(FMath::FloorToInt(Stamina)), FText::AsNumber(FMath::FloorToInt(MaxStamina))));
	ManaBar->SetVisibility(MaxMana > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	ManaBar->SetPercent(DAUIHudLogic::Fraction(Mana, MaxMana));

	// The owning client's copy of these tags is predicted by the dodge ability and is cosmetic; the server decides hits.
	const DAUIHudLogic::EDodgeState Dodge = DAUIHudLogic::ResolveDodgeState(
		ASC->HasMatchingGameplayTag(DAGameplayTags::State_Invulnerable),
		ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dodging));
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
	default:
		DodgeText->SetText(LOCTEXT("DodgeReady", "Dodge ready"));
		DodgeText->SetColorAndOpacity(FSlateColor(DAUIBuild::DimTextColor()));
		break;
	}
}

#undef LOCTEXT_NAMESPACE
