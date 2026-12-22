// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIWidgets.h"
#include "DAUISettingsPanel.generated.h"

class UButton;
class UCheckBox;
class UTextBlock;

/**
 * Settings & Controls Reference screen inside UDAUIRoot.
 * Lets players toggle HUD nameplates and minimap visibility, and shows all active DarkAge combat & UI controls.
 */
UCLASS()
class DAUI_API UDAUISettingsPanel : public UDAUIPanel
{
	GENERATED_BODY()

public:
	virtual FText GetTabTitle() const override;
	virtual void OnPanelShown() override;

protected:
	virtual UWidget* BuildLayout(UWidgetTree& Tree) override;

private:
	UFUNCTION() void HandleNameplatesChanged(bool bChecked);
	UFUNCTION() void HandleMinimapChanged(bool bChecked);
	UFUNCTION() void HandleDnDRollsChanged(bool bChecked);
	UFUNCTION() void HandleSubtitlesChanged(bool bChecked);
	UFUNCTION() void HandleColorBlindCycle();
	UFUNCTION() void HandleTextScaleCycle();

	void SyncFromSettings();

	UPROPERTY(Transient) TObjectPtr<UCheckBox> NameplatesToggle;
	UPROPERTY(Transient) TObjectPtr<UCheckBox> MinimapToggle;
	UPROPERTY(Transient) TObjectPtr<UCheckBox> DnDRollsToggle;
	UPROPERTY(Transient) TObjectPtr<UCheckBox> SubtitlesToggle;
	UPROPERTY(Transient) TObjectPtr<UButton> ColorBlindButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ColorBlindLabel;
	UPROPERTY(Transient) TObjectPtr<UButton> TextScaleButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TextScaleLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusText;
};
