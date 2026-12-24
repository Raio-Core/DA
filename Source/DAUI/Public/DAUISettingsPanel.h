// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAGraphicsPresets.h"
#include "DAGraphicsSubsystem.h"
#include "DAUIUserPrefs.h"
#include "DAUIWidgets.h"
#include "GenericPlatform/GenericWindow.h"
#include "DAUISettingsPanel.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;
class UWidgetSwitcher;

/**
 * Settings (Esc when nothing else is open): Graphics, Audio, Controls and Interface.
 * Graphics edits a draft and applies it on Apply: the engine's UGameUserSettings plus the upscaler and graphics card.
 * Presets, frame limits and Auto-detect come from UDAGraphicsPresets. Audio applies at once (see DAUIAudio). Controls rebinds the screen hotkeys and, when the project
 * turns on Enhanced Input user settings, every player-mappable action. Interface holds the HUD toggles (nameplates,
 * greetings, minimap, quest tracker) and d20 rolls. Everything is per machine; nothing reaches the server.
 */
UCLASS()
class DAUI_API UDAUISettingsPanel : public UDAUIPanel
{
	GENERATED_BODY()

public:
	virtual FText GetTabTitle() const override;
	virtual void OnPanelShown() override;
	virtual void OnPanelHidden() override;

	/** True while waiting for the player to press the key to bind; the subsystem ignores hotkeys meanwhile. */
	bool IsCapturingKey() const { return Capture != ECapture::None; }

protected:
	virtual UWidget* BuildLayout(UWidgetTree& Tree) override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	enum ESection : int32 { SectionGraphics, SectionAudio, SectionControls, SectionInterface, SectionCount };

	/** Every cycler row. Graphics quality rows run from RowViewDistance to RowReflections in FDAGraphicsLevels order. */
	enum ERow : int32
	{
		RowQuality, RowCard, RowWindowMode, RowResolution, RowUpscaler, RowResScale, RowVSync, RowFrameLimit,
		RowViewDistance, RowShadows, RowTextures, RowEffects, RowAntiAliasing, RowPostProcess, RowFoliage, RowShading, RowGlobalIllumination, RowReflections,
		RowMaster, RowMusic, RowSfx, RowAmbient, RowVoice,
		RowTracker, RowGuide, RowNameplates, RowGreetings, RowMinimap, RowDamageNumbers, RowCameraShake, RowDeathReplay, RowDice,
		RowSubtitles, RowFrost, RowColorBlind, RowTextScale,
		RowCount
	};
	static constexpr int32 FirstLevelRow = RowViewDistance;
	static constexpr int32 NumLevels = RowReflections - RowViewDistance + 1;

	enum EGroup : int32 { GroupSection = 1, GroupRebindUI = 2, GroupRebindInput = 3, GroupCycleBase = 100 };

	enum class ECapture : uint8 { None, Hotkey, InputAction };

	struct FGraphicsDraft
	{
		/** What the presets set: quality levels, render scale, upscaler. */
		FDAGraphicsChoices Choices;
		/** Index into the presets, INDEX_NONE = Custom. */
		int32 Preset = INDEX_NONE;
		/** Index into Cards, INDEX_NONE = automatic. */
		int32 Card = INDEX_NONE;
		EWindowMode::Type WindowMode = EWindowMode::WindowedFullscreen;
		FIntPoint Resolution = FIntPoint(1920, 1080);
		bool bVSync = false;
		float FrameLimit = 0.f;
	};

	/** One player-mappable Enhanced Input action, as listed on the Controls page. */
	struct FInputRow
	{
		FName MappingName;
		FText DisplayName;
		FText Category;
		FKey Key;
	};

	UFUNCTION() void HandleButton(UDAUISlotButton* Button);
	UFUNCTION() void HandleApply();
	UFUNCTION() void HandleDefaults();
	UFUNCTION() void HandleAutoDetect();

	void ShowSection(int32 Section);
	void AddCyclerRow(UWidgetTree& Tree, UVerticalBox* Into, ERow Row, const FText& Label);
	void AddHeading(UWidgetTree& Tree, UVerticalBox* Into, const FText& Label);
	void ReadGraphics();
	/** Something in Draft.Choices changed: names the preset again and lights up Apply. */
	void ChoicesChanged();
	void StepRow(ERow Row, int32 Step);
	void RefreshValues();
	FText ValueFor(ERow Row) const;
	void RebuildControls();
	void ReadInputRows();
	void FinishCapture(const FKey& Key);
	void SetCapturing(ECapture Kind, int32 Index);
	void SaveAudio();

	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> Sections;
	UPROPERTY(Transient) TArray<TObjectPtr<UDAUISlotButton>> SectionButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> ValueTexts;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> ControlsBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;
	UPROPERTY(Transient) TObjectPtr<UButton> ApplyButton;
	UPROPERTY(Transient) TObjectPtr<UButton> DefaultsButton;
	UPROPERTY(Transient) TObjectPtr<UButton> AutoButton;

	FGraphicsDraft Draft;
	bool bGraphicsDirty = false;
	TArray<FIntPoint> Resolutions;
	TArray<FDAGraphicsCard> Cards;
	TArray<FInputRow> InputRows;
	int32 CurrentSection = SectionGraphics;
	ECapture Capture = ECapture::None;
	int32 CaptureIndex = INDEX_NONE;
};
