// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DAUIRoot.generated.h"

class UDAUIPanel;
class UHorizontalBox;
class UWidgetSwitcher;
class UTextBlock;
class UDAUISlotButton;

/**
 * The window that holds the screens: a tab bar, a coin readout and one panel at a time.
 * Created and shown by UDAUISubsystem. Which panels exist is the PanelClasses list, so a Blueprint
 * subclass can add, remove or reorder screens without touching C++.
 */
UCLASS()
class DAUI_API UDAUIRoot : public UUserWidget
{
	GENERATED_BODY()

public:
	UDAUIRoot(const FObjectInitializer& ObjectInitializer);

	/** Screens in tab order. The defaults are the character, market and bounty screens. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DA|UI")
	TArray<TSubclassOf<UDAUIPanel>> PanelClasses;

	/** Shows tab Index (clamped) and tells the panels which one is open. */
	void ShowTab(int32 Index);

	int32 GetCurrentTab() const { return CurrentTab; }
	int32 NumTabs() const { return Panels.Num(); }

	/** Tells the open panel it is going away. */
	void NotifyClosed();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HandleTabClicked(UDAUISlotButton* Button);

	void RefreshCoins();

	UFUNCTION()
	void HandleCoinsChanged(int64 NewCoins);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDAUIPanel>> Panels;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDAUISlotButton>> TabButtons;

	UPROPERTY(Transient)
	TObjectPtr<UWidgetSwitcher> Switcher;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CoinText;

	int32 CurrentTab = INDEX_NONE;
	bool bCoinsBound = false;
};
