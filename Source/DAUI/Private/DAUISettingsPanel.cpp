// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUISettingsPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAUIMinimapSettings.h"
#include "DAUISettings.h"
#include "Dice/DADiceSubsystem.h"

#define LOCTEXT_NAMESPACE "DAUISettingsPanel"

namespace
{
	void AddKeybindRow(UWidgetTree& Tree, UVerticalBox* Parent, const FText& Key, const FText& Action)
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		UTextBlock* KeyLabel = nullptr;
		UBorder* Cap = DAUIBuild::KeyCap(Tree, Key, KeyLabel, 13);
		Row->AddChildToHorizontalBox(Cap)->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		Row->AddChildToHorizontalBox(DAUIBuild::Text(Tree, Action, 14))->SetVerticalAlignment(VAlign_Center);
		Parent->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}
}

FText UDAUISettingsPanel::GetTabTitle() const
{
	return LOCTEXT("TabTitle", "Settings");
}

UWidget* UDAUISettingsPanel::BuildLayout(UWidgetTree& Tree)
{
	UHorizontalBox* Root = Tree.ConstructWidget<UHorizontalBox>();

	// Left: UI & HUD preferences.
	UVerticalBox* LeftCol = Tree.ConstructWidget<UVerticalBox>();
	Root->AddChildToHorizontalBox(LeftCol)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	LeftCol->AddChildToVerticalBox(DAUIBuild::BoldText(Tree, LOCTEXT("HudPrefs", "HUD & Display"), 16, DAUIBuild::AccentColor()));
	LeftCol->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 4.f, 0.f, 10.f));

	auto AddToggle = [&](const FText& Label, TObjectPtr<UCheckBox>& OutBox)
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		OutBox = Tree.ConstructWidget<UCheckBox>();
		Row->AddChildToHorizontalBox(OutBox)->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		Row->AddChildToHorizontalBox(DAUIBuild::Text(Tree, Label, 14))->SetVerticalAlignment(VAlign_Center);
		LeftCol->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	};

	AddToggle(LOCTEXT("ShowNameplates", "Show NPC Nameplates"), NameplatesToggle);
	NameplatesToggle->OnCheckStateChanged.AddDynamic(this, &UDAUISettingsPanel::HandleNameplatesChanged);

	AddToggle(LOCTEXT("ShowMinimap", "Show Corner Minimap"), MinimapToggle);
	MinimapToggle->OnCheckStateChanged.AddDynamic(this, &UDAUISettingsPanel::HandleMinimapChanged);

	AddToggle(LOCTEXT("EnableDnDRolls", "D&D d20 Randomness Rolls"), DnDRollsToggle);
	DnDRollsToggle->OnCheckStateChanged.AddDynamic(this, &UDAUISettingsPanel::HandleDnDRollsChanged);

	LeftCol->AddChildToVerticalBox(DAUIBuild::BoldText(Tree, LOCTEXT("AccessHeader", "Accessibility"), 16, DAUIBuild::AccentColor()))->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	LeftCol->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 4.f, 0.f, 10.f));

	AddToggle(LOCTEXT("ShowBarkSubtitles", "Show Bark & Greeting Subtitles"), SubtitlesToggle);
	SubtitlesToggle->OnCheckStateChanged.AddDynamic(this, &UDAUISettingsPanel::HandleSubtitlesChanged);

	UHorizontalBox* PaletteRow = Tree.ConstructWidget<UHorizontalBox>();
	PaletteRow->AddChildToHorizontalBox(DAUIBuild::Text(Tree, LOCTEXT("ColorBlindLbl", "Zone & Marker Palette:"), 14))->SetVerticalAlignment(VAlign_Center);
	ColorBlindButton = DAUIBuild::TextButton(Tree, LOCTEXT("PaletteDefault", "Default"), 14);
	ColorBlindLabel = ColorBlindButton ? Cast<UTextBlock>(ColorBlindButton->GetChildAt(0)) : nullptr;
	ColorBlindButton->OnClicked.AddDynamic(this, &UDAUISettingsPanel::HandleColorBlindCycle);
	PaletteRow->AddChildToHorizontalBox(ColorBlindButton)->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	LeftCol->AddChildToVerticalBox(PaletteRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	UHorizontalBox* ScaleRow = Tree.ConstructWidget<UHorizontalBox>();
	ScaleRow->AddChildToHorizontalBox(DAUIBuild::Text(Tree, LOCTEXT("TextScaleLbl", "UI Text Size:"), 14))->SetVerticalAlignment(VAlign_Center);
	TextScaleButton = DAUIBuild::TextButton(Tree, LOCTEXT("ScaleNormal", "Normal (100%)"), 14);
	TextScaleLabel = TextScaleButton ? Cast<UTextBlock>(TextScaleButton->GetChildAt(0)) : nullptr;
	TextScaleButton->OnClicked.AddDynamic(this, &UDAUISettingsPanel::HandleTextScaleCycle);
	ScaleRow->AddChildToHorizontalBox(TextScaleButton)->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	LeftCol->AddChildToVerticalBox(ScaleRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	StatusText = DAUIBuild::Text(Tree, FText::GetEmpty(), 13);
	LeftCol->AddChildToVerticalBox(StatusText)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));

	// Right: Controls reference.
	UVerticalBox* RightCol = Tree.ConstructWidget<UVerticalBox>();
	UHorizontalBoxSlot* RightSlot = Root->AddChildToHorizontalBox(RightCol);
	RightSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	RightSlot->SetPadding(FMargin(24.f, 0.f, 0.f, 0.f));

	RightCol->AddChildToVerticalBox(DAUIBuild::BoldText(Tree, LOCTEXT("ControlsHeader", "Combat & World Controls"), 16, DAUIBuild::AccentColor()));
	RightCol->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 4.f, 0.f, 10.f));

	AddKeybindRow(Tree, RightCol, LOCTEXT("KeyLMB", "LMB"), LOCTEXT("ActLight", "Light Attack / Shoot"));
	AddKeybindRow(Tree, RightCol, LOCTEXT("KeyMMB", "MMB"), LOCTEXT("ActHeavy", "Heavy Attack (Guard Break)"));
	AddKeybindRow(Tree, RightCol, LOCTEXT("KeyRMB", "RMB"), LOCTEXT("ActBlock", "Block / Timed Parry"));
	AddKeybindRow(Tree, RightCol, LOCTEXT("KeyAlt", "L-Alt"), LOCTEXT("ActDodge", "Dodge Roll (i-frames)"));
	AddKeybindRow(Tree, RightCol, LOCTEXT("KeyX", "X"), LOCTEXT("ActHeal", "Apply Bandage (Out of Combat)"));
	AddKeybindRow(Tree, RightCol, LOCTEXT("KeyTab", "Tab"), LOCTEXT("ActLock", "Toggle Target Lock-On"));
	AddKeybindRow(Tree, RightCol, LOCTEXT("KeyShift", "L-Shift"), LOCTEXT("ActSprint", "Sprint"));
	AddKeybindRow(Tree, RightCol, LOCTEXT("KeySpace", "Space"), LOCTEXT("ActVault", "Jump / Vault / Mantle (Acrobatics)"));
	AddKeybindRow(Tree, RightCol, LOCTEXT("KeyE", "E"), LOCTEXT("ActInteract", "Interact / Talk / Loot"));

	SyncFromSettings();
	return Root;
}

void UDAUISettingsPanel::OnPanelShown()
{
	SyncFromSettings();
}

void UDAUISettingsPanel::SyncFromSettings()
{
	if (NameplatesToggle)
	{
		NameplatesToggle->SetIsChecked(GetDefault<UDAUISettings>()->bShowNpcNameplates);
	}
	if (MinimapToggle)
	{
		MinimapToggle->SetIsChecked(GetDefault<UDAUIMinimapSettings>()->bEnabled);
	}
	if (DnDRollsToggle)
	{
		const UDADiceSubsystem* Dice = UDADiceSubsystem::Get(this);
		DnDRollsToggle->SetIsChecked(Dice ? Dice->IsDnDRollsEnabled() : true);
	}
	const UDAUISettings* UISettings = GetDefault<UDAUISettings>();
	if (SubtitlesToggle)
	{
		SubtitlesToggle->SetIsChecked(UISettings->bShowBarkSubtitles);
	}
	if (ColorBlindLabel)
	{
		FText ModeText = LOCTEXT("ModeDefault", "Default");
		switch (UISettings->ColorBlindMode)
		{
		case EDAColorBlindMode::Deuteranopia: ModeText = LOCTEXT("ModeDeut", "Deuteranopia"); break;
		case EDAColorBlindMode::Protanopia:   ModeText = LOCTEXT("ModeProt", "Protanopia"); break;
		case EDAColorBlindMode::Tritanopia:   ModeText = LOCTEXT("ModeTrit", "Tritanopia"); break;
		case EDAColorBlindMode::HighContrast: ModeText = LOCTEXT("ModeHC", "High Contrast"); break;
		default: break;
		}
		ColorBlindLabel->SetText(ModeText);
	}
	if (TextScaleLabel)
	{
		const int32 Pct = FMath::RoundToInt(UISettings->UiTextScale * 100.f);
		TextScaleLabel->SetText(FText::Format(LOCTEXT("ScalePct", "{0}%"), FText::AsNumber(Pct)));
	}
}

void UDAUISettingsPanel::HandleNameplatesChanged(bool bChecked)
{
	UDAUISettings* Settings = GetMutableDefault<UDAUISettings>();
	Settings->bShowNpcNameplates = bChecked;
	Settings->SaveConfig();
	if (StatusText)
	{
		DAUIBuild::SetFeedback(StatusText, LOCTEXT("Saved", "Preference saved."), true);
	}
}

void UDAUISettingsPanel::HandleMinimapChanged(bool bChecked)
{
	UDAUIMinimapSettings* Settings = GetMutableDefault<UDAUIMinimapSettings>();
	Settings->bEnabled = bChecked;
	Settings->SaveConfig();
	if (StatusText)
	{
		DAUIBuild::SetFeedback(StatusText, LOCTEXT("Saved", "Preference saved."), true);
	}
}

void UDAUISettingsPanel::HandleDnDRollsChanged(bool bChecked)
{
	if (UDADiceSubsystem* Dice = UDADiceSubsystem::Get(this))
	{
		Dice->SetDnDRollsEnabled(bChecked);
	}
	if (StatusText)
	{
		DAUIBuild::SetFeedback(StatusText,
			bChecked ? LOCTEXT("DnDOn", "D&D d20 rolls enabled.") : LOCTEXT("DnDOff", "D&D d20 rolls disabled."),
			true);
	}
}

void UDAUISettingsPanel::HandleSubtitlesChanged(bool bChecked)
{
	UDAUISettings* Settings = GetMutableDefault<UDAUISettings>();
	Settings->bShowBarkSubtitles = bChecked;
	Settings->bShowNpcGreetings = bChecked;
	Settings->SaveConfig();
	if (StatusText)
	{
		DAUIBuild::SetFeedback(StatusText, LOCTEXT("Saved", "Preference saved."), true);
	}
}

void UDAUISettingsPanel::HandleColorBlindCycle()
{
	UDAUISettings* Settings = GetMutableDefault<UDAUISettings>();
	const uint8 Next = (static_cast<uint8>(Settings->ColorBlindMode) + 1) % 5;
	Settings->ColorBlindMode = static_cast<EDAColorBlindMode>(Next);
	Settings->SaveConfig();
	SyncFromSettings();
	if (StatusText)
	{
		DAUIBuild::SetFeedback(StatusText, LOCTEXT("PaletteSaved", "Zone & marker palette updated."), true);
	}
}

void UDAUISettingsPanel::HandleTextScaleCycle()
{
	UDAUISettings* Settings = GetMutableDefault<UDAUISettings>();
	if (Settings->UiTextScale < 1.05f)
	{
		Settings->UiTextScale = 1.15f;
	}
	else if (Settings->UiTextScale < 1.25f)
	{
		Settings->UiTextScale = 1.30f;
	}
	else
	{
		Settings->UiTextScale = 1.00f;
	}
	Settings->SaveConfig();
	SyncFromSettings();
	if (StatusText)
	{
		DAUIBuild::SetFeedback(StatusText, LOCTEXT("ScaleSaved", "UI text scale updated."), true);
	}
}

#undef LOCTEXT_NAMESPACE
