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
 * The window that holds the screens: an ornate header banner with active screen title and purse plaque,
 * a tab bar, and one panel at a time.
 * Created and shown by UDAUISubsystem. Which panels exist is the PanelClasses list, so a Blueprint
 * subclass can add, remove or reorder screens without touching C++.
 */
UCLASS()
class DAUI_API UDAUIRoot : public UUserWidget
{
	GENERATED_BODY()

public:
	UDAUIRoot(const FObjectInitializer& ObjectInitializer);

	/** Screens in tab order. The defaults are the 10 DarkAge screens. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DA|UI")
	TArray<TSubclassOf<UDAUIPanel>> PanelClasses;

	/** Shows tab Index (clamped) and tells the panels which one is open. */
	void ShowTab(int32 Index);

	int32 GetCurrentTab() const { return CurrentTab; }
	int32 NumTabs() const { return Panels.Num(); }

	/** The tab showing a panel of PanelClass (or a subclass), or INDEX_NONE. Keys find their screen this way, so reordering PanelClasses cannot send a key to the wrong tab. */
	int32 FindTabByClass(const UClass* PanelClass) const;

	template <typename T>
	T* FindPanel() const { return Cast<T>(GetPanel(FindTabByClass(T::StaticClass()))); }

	UDAUIPanel* GetPanel(int32 Index) const;

	/** Tells the open panel it is going away. */
	void NotifyClosed();

	/** Fades the window in; call when it opens from closed. */
	void PlayOpen();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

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
	TObjectPtr<UTextBlock> ActiveTitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CoinText;

	int32 CurrentTab = INDEX_NONE;
	float OpenFade = 1.f;
	bool bCoinsBound = false;
};
