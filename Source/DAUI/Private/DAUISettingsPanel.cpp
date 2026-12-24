// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUISettingsPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Combat/DACombatFeedbackSubsystem.h"
#include "DAUIDeathReplayLogic.h"
#include "DAUIMinimapSettings.h"
#include "DAUISettings.h"
#include "DAUISettingsLogic.h"
#include "Dice/DADiceSubsystem.h"
#include "DAUISubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UserSettings/EnhancedInputUserSettings.h"

#define LOCTEXT_NAMESPACE "DAUISettingsPanel"

namespace
{
	UEnhancedInputUserSettings* FindInputSettings(const APlayerController* PC)
	{
		const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
		const UEnhancedInputLocalPlayerSubsystem* Input = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
		return Input ? Input->GetUserSettings() : nullptr;
	}

	FText UpscalerName(EDAUpscaler Upscaler)
	{
		switch (Upscaler)
		{
		case EDAUpscaler::Temporal: return LOCTEXT("UpscalerTemporal", "Temporal (fastest)");
		case EDAUpscaler::FSR:      return LOCTEXT("UpscalerFsr", "AMD FSR");
		default:                    return LOCTEXT("UpscalerTsr", "TSR (sharper)");
		}
	}

	/** Picks the preset for this computer, applies it and saves. */
	void ApplyDetectedPreset(UGameUserSettings& Settings)
	{
		const UDAGraphicsPresets& Presets = UDAGraphicsPresets::Get();
		const int32 Picked = Presets.PickFor(FDAHardware::Read());
		if (Picked != INDEX_NONE)
		{
			Presets.ChoicesOf(Picked).Apply(Settings);
		}
		Settings.ApplySettings(false);
		UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
		Prefs.bGraphicsDetected = true;
		Prefs.SaveConfig();
	}

	FText OnOff(bool bOn)
	{
		return bOn ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off");
	}
}

FText UDAUISettingsPanel::GetTabTitle() const
{
	return LOCTEXT("Title", "Settings");
}

void UDAUISettingsPanel::AddHeading(UWidgetTree& Tree, UVerticalBox* Into, const FText& Label)
{
	Into->AddChildToVerticalBox(DAUIBuild::BoldText(Tree, Label, 15, DAUIBuild::AccentColor()))->SetPadding(FMargin(0.f, 10.f, 0.f, 2.f));
	Into->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
}

void UDAUISettingsPanel::AddCyclerRow(UWidgetTree& Tree, UVerticalBox* Into, ERow Row, const FText& Label)
{
	UHorizontalBox* Line = Tree.ConstructWidget<UHorizontalBox>();
	UHorizontalBoxSlot* LabelSlot = Line->AddChildToHorizontalBox(DAUIBuild::Text(Tree, Label, 14));
	LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LabelSlot->SetVerticalAlignment(VAlign_Center);

	for (const int32 Step : { -1, 1 })
	{
		UTextBlock* Arrow = nullptr;
		UDAUISlotButton* Button = DAUIBuild::SlotButton(Tree, GroupCycleBase + Row, Step, Arrow, 30.f, 26.f);
		Arrow->SetText(Step < 0 ? LOCTEXT("Prev", "<") : LOCTEXT("Next", ">"));
		Arrow->SetJustification(ETextJustify::Center);
		Button->OnSlotClicked.AddDynamic(this, &UDAUISettingsPanel::HandleButton);
		Line->AddChildToHorizontalBox(Button)->SetVerticalAlignment(VAlign_Center);
		if (Step < 0)
		{
			UTextBlock* Value = DAUIBuild::Text(Tree, FText::GetEmpty(), 14, DAUIBuild::AccentColor());
			Value->SetMinDesiredWidth(190.f);
			Value->SetJustification(ETextJustify::Center);
			Line->AddChildToHorizontalBox(Value)->SetVerticalAlignment(VAlign_Center);
			ValueTexts[Row] = Value;
		}
	}
	Into->AddChildToVerticalBox(DAUIBuild::Inset(Tree, Line, FMargin(10.f, 3.f)))->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
}

UWidget* UDAUISettingsPanel::BuildLayout(UWidgetTree& Tree)
{
	static_assert(NumLevels == FDAGraphicsLevels::Num, "One row per quality level.");
	ValueTexts.SetNum(RowCount);
	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();

	// Section tabs.
	UHorizontalBox* Tabs = Tree.ConstructWidget<UHorizontalBox>();
	const FText SectionNames[SectionCount] = { LOCTEXT("Graphics", "Graphics"), LOCTEXT("Audio", "Audio"), LOCTEXT("Controls", "Controls"), LOCTEXT("Interface", "Interface") };
	for (int32 i = 0; i < SectionCount; ++i)
	{
		UTextBlock* Label = nullptr;
		UDAUISlotButton* Tab = DAUIBuild::SlotButton(Tree, GroupSection, i, Label, 120.f, 28.f);
		Label->SetText(SectionNames[i]);
		Label->SetJustification(ETextJustify::Center);
		Tab->OnSlotClicked.AddDynamic(this, &UDAUISettingsPanel::HandleButton);
		Tabs->AddChildToHorizontalBox(Tab)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		SectionButtons.Add(Tab);
	}
	Column->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	Sections = Tree.ConstructWidget<UWidgetSwitcher>();

	// Graphics.
	{
		UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
		UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
		Scroll->AddChild(Box);
		AddHeading(Tree, Box, LOCTEXT("Display", "Display"));
		AddCyclerRow(Tree, Box, RowCard, LOCTEXT("Card", "Graphics card"));
		AddCyclerRow(Tree, Box, RowWindowMode, LOCTEXT("WindowMode", "Window mode"));
		AddCyclerRow(Tree, Box, RowResolution, LOCTEXT("Resolution", "Resolution"));
		AddCyclerRow(Tree, Box, RowVSync, LOCTEXT("VSync", "Vertical sync"));
		AddCyclerRow(Tree, Box, RowFrameLimit, LOCTEXT("FrameLimit", "Frame limit"));
		AddHeading(Tree, Box, LOCTEXT("Quality", "Quality"));
		AddCyclerRow(Tree, Box, RowQuality, LOCTEXT("Overall", "Overall preset"));
		AddCyclerRow(Tree, Box, RowUpscaler, LOCTEXT("Upscaler", "Upscaling"));
		AddCyclerRow(Tree, Box, RowResScale, LOCTEXT("ResScale", "Render scale"));
		AddCyclerRow(Tree, Box, RowViewDistance, LOCTEXT("ViewDistance", "View distance"));
		AddCyclerRow(Tree, Box, RowShadows, LOCTEXT("Shadows", "Shadows"));
		AddCyclerRow(Tree, Box, RowTextures, LOCTEXT("Textures", "Textures"));
		AddCyclerRow(Tree, Box, RowEffects, LOCTEXT("Effects", "Effects"));
		AddCyclerRow(Tree, Box, RowAntiAliasing, LOCTEXT("AA", "Anti-aliasing"));
		AddCyclerRow(Tree, Box, RowPostProcess, LOCTEXT("Post", "Post-processing"));
		AddCyclerRow(Tree, Box, RowFoliage, LOCTEXT("Foliage", "Foliage"));
		AddCyclerRow(Tree, Box, RowShading, LOCTEXT("Shading", "Shading"));
		AddCyclerRow(Tree, Box, RowGlobalIllumination, LOCTEXT("GI", "Global illumination"));
		AddCyclerRow(Tree, Box, RowReflections, LOCTEXT("Reflections", "Reflections"));
		Sections->AddChild(Scroll);
	}

	// Audio.
	{
		UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
		UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
		Scroll->AddChild(Box);
		AddHeading(Tree, Box, LOCTEXT("Volume", "Volume"));
		AddCyclerRow(Tree, Box, RowMaster, LOCTEXT("Master", "Master"));
		AddCyclerRow(Tree, Box, RowMusic, LOCTEXT("Music", "Music"));
		AddCyclerRow(Tree, Box, RowSfx, LOCTEXT("Sfx", "Effects"));
		AddCyclerRow(Tree, Box, RowAmbient, LOCTEXT("Ambient", "Ambience"));
		AddCyclerRow(Tree, Box, RowVoice, LOCTEXT("Voice", "Voices"));
		Sections->AddChild(Scroll);
	}

	// Controls: filled by RebuildControls, since the key list changes as keys are rebound.
	{
		UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
		ControlsBox = Tree.ConstructWidget<UVerticalBox>();
		Scroll->AddChild(ControlsBox);
		Sections->AddChild(Scroll);
	}

	// Interface.
	{
		UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
		UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
		Scroll->AddChild(Box);
		AddHeading(Tree, Box, LOCTEXT("Hud", "On screen"));
		AddCyclerRow(Tree, Box, RowTracker, LOCTEXT("Tracker", "Quest tracker"));
		AddCyclerRow(Tree, Box, RowGuide, LOCTEXT("Guide", "First steps guide"));
		AddCyclerRow(Tree, Box, RowMinimap, LOCTEXT("Minimap", "Corner minimap"));
		AddCyclerRow(Tree, Box, RowNameplates, LOCTEXT("Nameplates", "Names over people"));
		AddCyclerRow(Tree, Box, RowGreetings, LOCTEXT("Greetings", "Greetings from passers-by"));
		AddCyclerRow(Tree, Box, RowDamageNumbers, LOCTEXT("DamageNumbers", "Damage numbers"));
		AddCyclerRow(Tree, Box, RowCameraShake, LOCTEXT("CameraShake", "Camera shake on hits"));
		AddCyclerRow(Tree, Box, RowDeathReplay, LOCTEXT("DeathReplay", "Replay of your death"));
		AddHeading(Tree, Box, LOCTEXT("Rules", "Rules"));
		AddCyclerRow(Tree, Box, RowDice, LOCTEXT("Dice", "d20 rolls on checks"));
		AddHeading(Tree, Box, LOCTEXT("Accessibility", "Accessibility"));
		AddCyclerRow(Tree, Box, RowSubtitles, LOCTEXT("Subtitles", "Bark subtitles"));
		AddCyclerRow(Tree, Box, RowFrost, LOCTEXT("Frost", "Frost on screen when cold"));
		AddCyclerRow(Tree, Box, RowColorBlind, LOCTEXT("ColorBlind", "Zone & marker palette"));
		AddCyclerRow(Tree, Box, RowTextScale, LOCTEXT("TextScale", "UI text size"));
		Sections->AddChild(Scroll);
	}
	Column->AddChildToVerticalBox(Sections)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Bottom bar.
	UHorizontalBox* Bottom = Tree.ConstructWidget<UHorizontalBox>();
	FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 13, DAUIBuild::DimTextColor());
	FeedbackText->SetAutoWrapText(true);
	UHorizontalBoxSlot* FeedbackSlot = Bottom->AddChildToHorizontalBox(FeedbackText);
	FeedbackSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	FeedbackSlot->SetVerticalAlignment(VAlign_Center);
	AutoButton = DAUIBuild::TextButton(Tree, LOCTEXT("Auto", "Auto-detect"), 14);
	Bottom->AddChildToHorizontalBox(AutoButton)->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
	DefaultsButton = DAUIBuild::TextButton(Tree, LOCTEXT("Defaults", "Defaults"), 14);
	Bottom->AddChildToHorizontalBox(DefaultsButton)->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
	ApplyButton = DAUIBuild::TextButton(Tree, LOCTEXT("Apply", "Apply"), 14);
	Bottom->AddChildToHorizontalBox(ApplyButton)->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
	Column->AddChildToVerticalBox(Bottom)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
	return Column;
}

void UDAUISettingsPanel::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	ApplyButton->OnClicked.AddUniqueDynamic(this, &UDAUISettingsPanel::HandleApply);
	DefaultsButton->OnClicked.AddUniqueDynamic(this, &UDAUISettingsPanel::HandleDefaults);
	AutoButton->OnClicked.AddUniqueDynamic(this, &UDAUISettingsPanel::HandleAutoDetect);
}

void UDAUISettingsPanel::OnPanelShown()
{
	ReadGraphics();
	ShowSection(CurrentSection);
}

void UDAUISettingsPanel::OnPanelHidden()
{
	SetCapturing(ECapture::None, INDEX_NONE);
	// Leaving without Apply drops the graphics draft rather than applying it behind the player's back.
	bGraphicsDirty = false;
}

void UDAUISettingsPanel::ShowSection(int32 Section)
{
	CurrentSection = FMath::Clamp(Section, 0, SectionCount - 1);
	Sections->SetActiveWidgetIndex(CurrentSection);
	for (int32 i = 0; i < SectionButtons.Num(); ++i)
	{
		DAUIBuild::SetButtonColor(SectionButtons[i], i == CurrentSection ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
	}
	const bool bGraphics = CurrentSection == SectionGraphics;
	DefaultsButton->SetVisibility(CurrentSection == SectionInterface ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	ApplyButton->SetVisibility(bGraphics ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	AutoButton->SetVisibility(bGraphics ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	SetCapturing(ECapture::None, INDEX_NONE);
	if (CurrentSection == SectionControls)
	{
		RebuildControls();
	}
	FeedbackText->SetText(bGraphics
		? LOCTEXT("GraphicsHint", "Changes take effect when you press Apply.")
		: LOCTEXT("InstantHint", "Changes take effect at once and are saved on this computer."));
	FeedbackText->SetColorAndOpacity(FSlateColor(DAUIBuild::DimTextColor()));
	RefreshValues();
}

void UDAUISettingsPanel::ReadGraphics()
{
	const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	if (!Settings)
	{
		return;
	}
	Draft.Choices = FDAGraphicsChoices::ReadCurrent(*Settings);
	Draft.Preset = UDAGraphicsPresets::Get().Find(Draft.Choices);
	Cards = UDAGraphicsSubsystem::ListCards();
	const int32 CardIndex = UDAUIUserPrefs::Get().GraphicsCardIndex;
	Draft.Card = CardIndex == INDEX_NONE ? INDEX_NONE
		: Cards.IndexOfByPredicate([CardIndex](const FDAGraphicsCard& Card) { return Card.Index == CardIndex; });
	Draft.WindowMode = Settings->GetFullscreenMode();
	Draft.Resolution = Settings->GetScreenResolution();
	Draft.bVSync = Settings->IsVSyncEnabled();
	Draft.FrameLimit = Settings->GetFrameRateLimit();

	Resolutions.Reset();
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	if (!Resolutions.Contains(Draft.Resolution))
	{
		Resolutions.Add(Draft.Resolution);
		Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X * A.Y < B.X * B.Y; });
	}
	bGraphicsDirty = false;
}

FText UDAUISettingsPanel::ValueFor(ERow Row) const
{
	const UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
	switch (Row)
	{
	case RowQuality:
	{
		const TArray<FDAGraphicsPreset>& Presets = UDAGraphicsPresets::Get().Presets;
		return Presets.IsValidIndex(Draft.Preset) ? Presets[Draft.Preset].DisplayName : DAUISettingsLogic::QualityName(INDEX_NONE);
	}
	case RowCard:        return Cards.IsValidIndex(Draft.Card) ? FText::FromString(Cards[Draft.Card].Name) : LOCTEXT("CardAuto", "Automatic");
	case RowUpscaler:    return UpscalerName(Draft.Choices.Upscaler);
	case RowWindowMode:  return DAUISettingsLogic::WindowModeName(Draft.WindowMode);
	case RowResolution:  return DAUISettingsLogic::ResolutionName(Draft.Resolution);
	case RowResScale:    return FText::Format(LOCTEXT("Scale", "{0}%"), FText::AsNumber(FMath::RoundToInt(Draft.Choices.ScreenPercentage)));
	case RowVSync:       return OnOff(Draft.bVSync);
	case RowFrameLimit:  return DAUISettingsLogic::FrameLimitName(Draft.FrameLimit);
	case RowMaster:      return DAUISettingsLogic::Percent(Prefs.MasterVolume);
	case RowMusic:       return DAUISettingsLogic::Percent(Prefs.MusicVolume);
	case RowSfx:         return DAUISettingsLogic::Percent(Prefs.EffectsVolume);
	case RowAmbient:     return DAUISettingsLogic::Percent(Prefs.AmbientVolume);
	case RowVoice:       return DAUISettingsLogic::Percent(Prefs.VoiceVolume);
	case RowTracker:     return OnOff(Prefs.bShowQuestTracker);
	case RowGuide:       return OnOff(Prefs.bShowGuide);
	case RowFrost:       return OnOff(Prefs.bShowWeatherFrost);
	case RowNameplates:  return OnOff(GetDefault<UDAUISettings>()->bShowNpcNameplates);
	case RowGreetings:   return OnOff(GetDefault<UDAUISettings>()->bShowNpcGreetings);
	case RowMinimap:     return OnOff(GetDefault<UDAUIMinimapSettings>()->bEnabled);
	case RowDamageNumbers: return OnOff(Prefs.bShowDamageNumbers);
	case RowCameraShake: return OnOff(Prefs.bCameraShake);
	case RowDeathReplay: return DAUIDeathReplayLogic::ChoiceName(Prefs.DeathReplay);
	case RowDice:
	{
		const UDADiceSubsystem* Dice = UDADiceSubsystem::Get(this);
		return OnOff(Dice ? Dice->IsDnDRollsEnabled() : true);
	}
	case RowSubtitles:   return OnOff(GetDefault<UDAUISettings>()->bShowBarkSubtitles);
	case RowColorBlind:
	{
		switch (GetDefault<UDAUISettings>()->ColorBlindMode)
		{
		case EDAColorBlindMode::Deuteranopia: return LOCTEXT("ModeDeut", "Deuteranopia");
		case EDAColorBlindMode::Protanopia:   return LOCTEXT("ModeProt", "Protanopia");
		case EDAColorBlindMode::Tritanopia:   return LOCTEXT("ModeTrit", "Tritanopia");
		case EDAColorBlindMode::HighContrast: return LOCTEXT("ModeHC", "High Contrast");
		default:                              return LOCTEXT("ModeDefault", "Default");
		}
	}
	case RowTextScale:
		return FText::Format(LOCTEXT("ScalePct", "{0}%"), FText::AsNumber(FMath::RoundToInt(GetDefault<UDAUISettings>()->UiTextScale * 100.f)));
	default:
		if (Row >= FirstLevelRow && Row < FirstLevelRow + NumLevels)
		{
			return DAUISettingsLogic::QualityName(Draft.Choices.Levels[Row - FirstLevelRow]);
		}
		return FText::GetEmpty();
	}
}

void UDAUISettingsPanel::RefreshValues()
{
	for (int32 Row = 0; Row < RowCount; ++Row)
	{
		if (ValueTexts.IsValidIndex(Row) && ValueTexts[Row])
		{
			ValueTexts[Row]->SetText(ValueFor(static_cast<ERow>(Row)));
		}
	}
	if (ApplyButton)
	{
		ApplyButton->SetIsEnabled(bGraphicsDirty);
	}
}

void UDAUISettingsPanel::StepRow(ERow Row, int32 Step)
{
	UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
	bool bAudio = false;
	switch (Row)
	{
	case RowQuality:
	{
		const UDAGraphicsPresets& Presets = UDAGraphicsPresets::Get();
		if (!Presets.Presets.IsEmpty())
		{
			// From Custom, start in the middle.
			const int32 Current = Draft.Preset == INDEX_NONE ? Presets.Presets.Num() / 2 : Draft.Preset;
			Draft.Preset = DAUISettingsLogic::Step(Current, Step, Presets.Presets.Num());
			Draft.Choices = Presets.ChoicesOf(Draft.Preset);
			bGraphicsDirty = true;
		}
		break;
	}
	case RowCard:
		// Entry 0 is Automatic.
		Draft.Card = DAUISettingsLogic::Cycle(Draft.Card + 1, Step, Cards.Num() + 1) - 1;
		bGraphicsDirty = true;
		break;
	case RowUpscaler:
	{
		const int32 Count = UDAGraphicsPresets::Get().IsUpscalerAvailable(EDAUpscaler::FSR) ? 3 : 2;
		Draft.Choices.Upscaler = static_cast<EDAUpscaler>(DAUISettingsLogic::Cycle(static_cast<int32>(Draft.Choices.Upscaler), Step, Count));
		ChoicesChanged();
		break;
	}
	case RowWindowMode:
	{
		const TArray<EWindowMode::Type>& Modes = DAUISettingsLogic::WindowModes();
		const int32 Index = FMath::Max(0, Modes.IndexOfByKey(Draft.WindowMode));
		Draft.WindowMode = Modes[DAUISettingsLogic::Cycle(Index, Step, Modes.Num())];
		bGraphicsDirty = true;
		break;
	}
	case RowResolution:
		if (!Resolutions.IsEmpty())
		{
			const int32 Index = FMath::Max(0, DAUISettingsLogic::ResolutionIndex(Resolutions, Draft.Resolution));
			Draft.Resolution = Resolutions[DAUISettingsLogic::Step(Index, Step, Resolutions.Num())];
			bGraphicsDirty = true;
		}
		break;
	case RowResScale:
		Draft.Choices.ScreenPercentage = DAUISettingsLogic::StepResolutionScale(Draft.Choices.ScreenPercentage, Step);
		ChoicesChanged();
		break;
	case RowVSync:
		Draft.bVSync = !Draft.bVSync;
		bGraphicsDirty = true;
		break;
	case RowFrameLimit:
	{
		const TArray<float>& Limits = UDAGraphicsPresets::Get().FrameLimits;
		if (!Limits.IsEmpty())
		{
			Draft.FrameLimit = Limits[DAUISettingsLogic::Step(DAUISettingsLogic::FrameLimitIndex(Limits, Draft.FrameLimit), Step, Limits.Num())];
			bGraphicsDirty = true;
		}
		break;
	}
	case RowMaster:  Prefs.MasterVolume = DAUISettingsLogic::StepVolume(Prefs.MasterVolume, Step); bAudio = true; break;
	case RowMusic:   Prefs.MusicVolume = DAUISettingsLogic::StepVolume(Prefs.MusicVolume, Step); bAudio = true; break;
	case RowSfx:     Prefs.EffectsVolume = DAUISettingsLogic::StepVolume(Prefs.EffectsVolume, Step); bAudio = true; break;
	case RowAmbient: Prefs.AmbientVolume = DAUISettingsLogic::StepVolume(Prefs.AmbientVolume, Step); bAudio = true; break;
	case RowVoice:   Prefs.VoiceVolume = DAUISettingsLogic::StepVolume(Prefs.VoiceVolume, Step); bAudio = true; break;
	case RowTracker:
		Prefs.bShowQuestTracker = !Prefs.bShowQuestTracker;
		Prefs.SaveConfig();
		break;
	case RowGuide:
		Prefs.bShowGuide = !Prefs.bShowGuide;
		Prefs.SaveConfig();
		break;
	case RowFrost:
		Prefs.bShowWeatherFrost = !Prefs.bShowWeatherFrost;
		Prefs.SaveConfig();
		break;
	case RowNameplates:
	{
		UDAUISettings* Settings = GetMutableDefault<UDAUISettings>();
		Settings->bShowNpcNameplates = !Settings->bShowNpcNameplates;
		Settings->SaveConfig();
		break;
	}
	case RowGreetings:
	{
		UDAUISettings* Settings = GetMutableDefault<UDAUISettings>();
		Settings->bShowNpcGreetings = !Settings->bShowNpcGreetings;
		Settings->SaveConfig();
		break;
	}
	case RowMinimap:
	{
		UDAUIMinimapSettings* Settings = GetMutableDefault<UDAUIMinimapSettings>();
		Settings->bEnabled = !Settings->bEnabled;
		Settings->SaveConfig();
		break;
	}
	case RowDamageNumbers:
		Prefs.bShowDamageNumbers = !Prefs.bShowDamageNumbers;
		Prefs.SaveConfig();
		break;
	case RowCameraShake:
		Prefs.bCameraShake = !Prefs.bCameraShake;
		Prefs.SaveConfig();
		if (UDACombatFeedbackSubsystem* Feedback = GetWorld() ? GetWorld()->GetSubsystem<UDACombatFeedbackSubsystem>() : nullptr)
		{
			Feedback->SetPlayerShakeScale(Prefs.bCameraShake ? 1.f : 0.f);
		}
		break;
	case RowDeathReplay:
		Prefs.DeathReplay = static_cast<EDADeathReplayChoice>(DAUISettingsLogic::Cycle(
			static_cast<int32>(Prefs.DeathReplay), Step, static_cast<int32>(EDADeathReplayChoice::Count)));
		Prefs.SaveConfig();
		break;
	case RowDice:
		if (UDADiceSubsystem* Dice = UDADiceSubsystem::Get(this))
		{
			Dice->SetDnDRollsEnabled(!Dice->IsDnDRollsEnabled());
		}
		break;
	case RowSubtitles:
	{
		UDAUISettings* Settings = GetMutableDefault<UDAUISettings>();
		Settings->bShowBarkSubtitles = !Settings->bShowBarkSubtitles;
		Settings->bShowNpcGreetings = Settings->bShowBarkSubtitles;
		Settings->SaveConfig();
		break;
	}
	case RowColorBlind:
	{
		UDAUISettings* Settings = GetMutableDefault<UDAUISettings>();
		const int32 Next = DAUISettingsLogic::Step(static_cast<int32>(Settings->ColorBlindMode), Step, 5);
		Settings->ColorBlindMode = static_cast<EDAColorBlindMode>(Next);
		Settings->SaveConfig();
		break;
	}
	case RowTextScale:
	{
		UDAUISettings* Settings = GetMutableDefault<UDAUISettings>();
		static constexpr float Scales[] = { 1.00f, 1.15f, 1.30f };
		int32 Idx = 0;
		if (Settings->UiTextScale >= 1.22f) { Idx = 2; }
		else if (Settings->UiTextScale >= 1.07f) { Idx = 1; }
		Idx = DAUISettingsLogic::Step(Idx, Step, 3);
		Settings->UiTextScale = Scales[Idx];
		Settings->SaveConfig();
		break;
	}
	default:
		if (Row >= FirstLevelRow && Row < FirstLevelRow + NumLevels)
		{
			int32& Level = Draft.Choices.Levels[Row - FirstLevelRow];
			Level = DAUISettingsLogic::Step(Level, Step, DAUISettingsLogic::NumQualityLevels);
			ChoicesChanged();
		}
		break;
	}
	if (bAudio)
	{
		SaveAudio();
	}
	RefreshValues();
}

void UDAUISettingsPanel::ChoicesChanged()
{
	Draft.Preset = UDAGraphicsPresets::Get().Find(Draft.Choices);
	bGraphicsDirty = true;
}

void UDAUISettingsPanel::SaveAudio()
{
	UDAUIUserPrefs::Get().SaveConfig();
	DAUIAudio::Apply(this);
}

void UDAUISettingsPanel::HandleApply()
{
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	if (!Settings)
	{
		return;
	}
	Draft.Choices.Apply(*Settings);
	Settings->SetFullscreenMode(Draft.WindowMode);
	Settings->SetScreenResolution(Draft.Resolution);
	Settings->SetVSyncEnabled(Draft.bVSync);
	Settings->SetFrameRateLimit(Draft.FrameLimit);
	Settings->ApplySettings(false); // also saves GameUserSettings.ini

	UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
	const FDAGraphicsCard Card = Cards.IsValidIndex(Draft.Card) ? Cards[Draft.Card] : FDAGraphicsCard();
	const bool bNewCard = Card.Index != Prefs.GraphicsCardIndex && UDAGraphicsSubsystem::ChooseCard(Card);
	Prefs.bGraphicsDetected = true;
	Prefs.SaveConfig();
	ReadGraphics();
	RefreshValues();
	DAUIBuild::SetFeedback(FeedbackText, bNewCard
		? LOCTEXT("AppliedCard", "Graphics settings applied and saved. Restart the game to change the graphics card.")
		: LOCTEXT("Applied", "Graphics settings applied and saved."), true);
}

void UDAUISettingsPanel::HandleDefaults()
{
	switch (CurrentSection)
	{
	case SectionGraphics:
		if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
		{
			Settings->SetToDefaults();
			UDAGraphicsSubsystem::ChooseCard(FDAGraphicsCard());
			ApplyDetectedPreset(*Settings);
			ReadGraphics();
			DAUIBuild::SetFeedback(FeedbackText, LOCTEXT("GraphicsReset", "Graphics set back to the defaults."), true);
		}
		break;
	case SectionAudio:
	{
		UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
		// The class default object is the live prefs, so the defaults are written out here.
		Prefs.MasterVolume = 1.f;
		Prefs.MusicVolume = 0.8f;
		Prefs.EffectsVolume = 1.f;
		Prefs.AmbientVolume = 1.f;
		Prefs.VoiceVolume = 1.f;
		SaveAudio();
		DAUIBuild::SetFeedback(FeedbackText, LOCTEXT("AudioReset", "Volumes set back to the defaults."), true);
		break;
	}
	case SectionControls:
		UDAUIUserPrefs::Get().ResetHotkeys();
		UDAUIUserPrefs::Get().SaveConfig();
		RebuildControls();
		DAUIBuild::SetFeedback(FeedbackText, LOCTEXT("KeysReset", "Screen keys set back to the defaults."), true);
		break;
	default:
		break;
	}
	RefreshValues();
}

void UDAUISettingsPanel::HandleAutoDetect()
{
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	if (!Settings)
	{
		return;
	}
	ApplyDetectedPreset(*Settings);
	ReadGraphics();
	RefreshValues();
	DAUIBuild::SetFeedback(FeedbackText, LOCTEXT("Detected", "Picked settings for this computer and applied them."), true);
}

void UDAUISettingsPanel::ReadInputRows()
{
	InputRows.Reset();
	const UEnhancedInputUserSettings* Settings = FindInputSettings(GetOwningPlayer());
	const UEnhancedPlayerMappableKeyProfile* Profile = Settings ? Settings->GetActiveKeyProfile() : nullptr;
	if (!Profile)
	{
		return;
	}
	for (const TPair<FName, FKeyMappingRow>& Pair : Profile->GetPlayerMappingRows())
	{
		const FPlayerKeyMapping* Chosen = nullptr;
		for (const FPlayerKeyMapping& Mapping : Pair.Value.Mappings)
		{
			if (!Chosen || Mapping.GetSlot() == EPlayerMappableKeySlot::First)
			{
				Chosen = &Mapping;
			}
		}
		if (Chosen)
		{
			FInputRow& Row = InputRows.AddDefaulted_GetRef();
			Row.MappingName = Pair.Key;
			Row.DisplayName = Chosen->GetDisplayName().IsEmpty() ? FText::FromName(Pair.Key) : Chosen->GetDisplayName();
			Row.Category = Chosen->GetDisplayCategory();
			Row.Key = Chosen->GetCurrentKey();
		}
	}
	InputRows.Sort([](const FInputRow& A, const FInputRow& B)
	{
		const int32 Cat = A.Category.CompareTo(B.Category);
		return Cat != 0 ? Cat < 0 : A.DisplayName.CompareTo(B.DisplayName) < 0;
	});
}

void UDAUISettingsPanel::RebuildControls()
{
	if (!WidgetTree || !ControlsBox)
	{
		return;
	}
	UWidgetTree& Tree = *WidgetTree;
	DAUIBuild::Clear(ControlsBox);
	const UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();

	auto AddKeyRow = [this, &Tree](const FText& Label, const FText& KeyName, int32 Group, int32 Index, bool bWaiting)
	{
		UHorizontalBox* Line = Tree.ConstructWidget<UHorizontalBox>();
		UHorizontalBoxSlot* LabelSlot = Line->AddChildToHorizontalBox(DAUIBuild::Text(Tree, Label, 14));
		LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		UTextBlock* KeyLabel = nullptr;
		UDAUISlotButton* Button = DAUIBuild::SlotButton(Tree, Group, Index, KeyLabel, 190.f, 26.f);
		KeyLabel->SetJustification(ETextJustify::Center);
		KeyLabel->SetText(bWaiting ? LOCTEXT("PressKey", "Press a key  (Esc cancels)") : KeyName);
		KeyLabel->SetColorAndOpacity(FSlateColor(bWaiting ? DAUIBuild::TextColor() : DAUIBuild::AccentColor()));
		if (bWaiting)
		{
			DAUIBuild::SetButtonColor(Button, DAUIBuild::SelectedColor());
		}
		Button->OnSlotClicked.AddDynamic(this, &UDAUISettingsPanel::HandleButton);
		Line->AddChildToHorizontalBox(Button)->SetVerticalAlignment(VAlign_Center);
		ControlsBox->AddChildToVerticalBox(DAUIBuild::Inset(Tree, Line, FMargin(10.f, 3.f)))->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
	};

	AddHeading(Tree, ControlsBox, LOCTEXT("ScreenKeys", "Screens"));
	for (int32 i = 0; i < static_cast<int32>(EDAUIHotkey::Count); ++i)
	{
		const EDAUIHotkey Which = static_cast<EDAUIHotkey>(i);
		AddKeyRow(UDAUIUserPrefs::HotkeyName(Which), Prefs.GetHotkey(Which).GetDisplayName(), GroupRebindUI, i,
			Capture == ECapture::Hotkey && CaptureIndex == i);
	}
	ControlsBox->AddChildToVerticalBox(DAUIBuild::Text(Tree, LOCTEXT("EscNote", "Esc always closes a window, or opens this menu."), 12, DAUIBuild::DimTextColor()))
		->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));

	AddHeading(Tree, ControlsBox, LOCTEXT("Movement", "Movement and combat"));
	ReadInputRows();
	if (InputRows.IsEmpty())
	{
		// Not rebindable yet: show the default layout so the player still knows the keys.
		const TPair<FText, FText> Defaults[] = {
			{ LOCTEXT("KeyLMB", "Left mouse"), LOCTEXT("ActLight", "Light attack / shoot") },
			{ LOCTEXT("KeyMMB", "Middle mouse"), LOCTEXT("ActHeavy", "Heavy attack (breaks guard)") },
			{ LOCTEXT("KeyRMB", "Right mouse"), LOCTEXT("ActBlock", "Block / timed parry") },
			{ LOCTEXT("KeyAlt", "Left Alt"), LOCTEXT("ActDodge", "Dodge roll") },
			{ LOCTEXT("KeyX", "X"), LOCTEXT("ActHeal", "Bandage (out of combat)") },
			{ LOCTEXT("KeyTab", "Tab"), LOCTEXT("ActLock", "Lock on to a target") },
			{ LOCTEXT("KeyShift", "Left Shift"), LOCTEXT("ActSprint", "Sprint") },
			{ LOCTEXT("KeySpace", "Space"), LOCTEXT("ActJump", "Jump / vault / climb") },
			{ LOCTEXT("KeyN", "N"), LOCTEXT("ActMinimap", "Minimap (Shift+N to move it)") },
		};
		for (const TPair<FText, FText>& Entry : Defaults)
		{
			UHorizontalBox* Line = Tree.ConstructWidget<UHorizontalBox>();
			UHorizontalBoxSlot* LabelSlot = Line->AddChildToHorizontalBox(DAUIBuild::Text(Tree, Entry.Value, 14));
			LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			LabelSlot->SetVerticalAlignment(VAlign_Center);
			UTextBlock* KeyLabel = nullptr;
			Line->AddChildToHorizontalBox(DAUIBuild::KeyCap(Tree, Entry.Key, KeyLabel, 13));
			ControlsBox->AddChildToVerticalBox(DAUIBuild::Inset(Tree, Line, FMargin(10.f, 3.f)))->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
		}
		UTextBlock* Note = DAUIBuild::Text(Tree,
			LOCTEXT("NoInputSettings", "These become rebindable here once the game marks them as player-mappable (Enhanced Input user settings)."),
			12, DAUIBuild::DimTextColor());
		Note->SetAutoWrapText(true);
		ControlsBox->AddChildToVerticalBox(Note)->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
	}
	FText LastCategory;
	for (int32 i = 0; i < InputRows.Num(); ++i)
	{
		const FInputRow& Row = InputRows[i];
		if (!Row.Category.IsEmpty() && !Row.Category.EqualTo(LastCategory))
		{
			ControlsBox->AddChildToVerticalBox(DAUIBuild::Text(Tree, Row.Category, 13, DAUIBuild::DimTextColor()))->SetPadding(FMargin(0.f, 6.f, 0.f, 2.f));
			LastCategory = Row.Category;
		}
		AddKeyRow(Row.DisplayName, Row.Key.GetDisplayName(), GroupRebindInput, i, Capture == ECapture::InputAction && CaptureIndex == i);
	}
	RefreshValues();
}

void UDAUISettingsPanel::SetCapturing(ECapture Kind, int32 Index)
{
	Capture = Kind;
	CaptureIndex = Kind == ECapture::None ? INDEX_NONE : Index;
	if (UWorld* World = GetWorld())
	{
		if (UDAUISubsystem* Subsystem = World->GetSubsystem<UDAUISubsystem>())
		{
			Subsystem->SetKeyCaptureActive(Kind != ECapture::None);
		}
	}
	if (Kind != ECapture::None)
	{
		SetKeyboardFocus();
	}
}

void UDAUISettingsPanel::FinishCapture(const FKey& Key)
{
	const ECapture Kind = Capture;
	const int32 Index = CaptureIndex;
	SetCapturing(ECapture::None, INDEX_NONE);

	if (Key == EKeys::Escape)
	{
		DAUIBuild::SetFeedback(FeedbackText, LOCTEXT("Cancelled", "Left as it was."), true);
	}
	else if (!DAUISettingsLogic::IsBindableKey(Key))
	{
		DAUIBuild::SetFeedback(FeedbackText, LOCTEXT("BadKey", "That key cannot be used."), false);
	}
	else if (Kind == ECapture::Hotkey)
	{
		UDAUIUserPrefs& Prefs = UDAUIUserPrefs::Get();
		Prefs.SetHotkey(static_cast<EDAUIHotkey>(Index), Key);
		Prefs.SaveConfig();
		DAUIBuild::SetFeedback(FeedbackText,
			FText::Format(LOCTEXT("Bound", "{0} is now {1}."), UDAUIUserPrefs::HotkeyName(static_cast<EDAUIHotkey>(Index)), Key.GetDisplayName()), true);
	}
	else if (Kind == ECapture::InputAction && InputRows.IsValidIndex(Index))
	{
		UEnhancedInputUserSettings* Settings = FindInputSettings(GetOwningPlayer());
		if (Settings)
		{
			FMapPlayerKeyArgs Args;
			Args.MappingName = InputRows[Index].MappingName;
			Args.Slot = EPlayerMappableKeySlot::First;
			Args.NewKey = Key;
			FGameplayTagContainer Failure;
			Settings->MapPlayerKey(Args, Failure);
			if (Failure.IsEmpty())
			{
				Settings->ApplySettings();
				Settings->SaveSettings();
				DAUIBuild::SetFeedback(FeedbackText,
					FText::Format(LOCTEXT("BoundAction", "{0} is now {1}."), InputRows[Index].DisplayName, Key.GetDisplayName()), true);
			}
			else
			{
				DAUIBuild::SetFeedback(FeedbackText, LOCTEXT("BindFailed", "That key could not be bound."), false);
			}
		}
	}
	RebuildControls();
}

FReply UDAUISettingsPanel::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (Capture != ECapture::None)
	{
		FinishCapture(InKeyEvent.GetKey());
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UDAUISettingsPanel::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Left click is how the player picks rows, so it cannot be captured; the other buttons can.
	if (Capture != ECapture::None && InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		FinishCapture(InMouseEvent.GetEffectingButton());
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UDAUISettingsPanel::HandleButton(UDAUISlotButton* Button)
{
	if (!Button)
	{
		return;
	}
	if (Button->Group == GroupSection)
	{
		ShowSection(Button->Index);
	}
	else if (Button->Group == GroupRebindUI)
	{
		SetCapturing(ECapture::Hotkey, Button->Index);
		RebuildControls();
	}
	else if (Button->Group == GroupRebindInput)
	{
		SetCapturing(ECapture::InputAction, Button->Index);
		RebuildControls();
	}
	else if (Button->Group >= GroupCycleBase && Button->Group < GroupCycleBase + RowCount)
	{
		StepRow(static_cast<ERow>(Button->Group - GroupCycleBase), Button->Index);
	}
}

#undef LOCTEXT_NAMESPACE
