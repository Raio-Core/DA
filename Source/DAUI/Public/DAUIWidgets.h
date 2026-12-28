// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DAUIWidgets.generated.h"

class ADAPlayerState;
class UMaterialInterface;
class UPanelWidget;
class UTextBlock;
class UTexture2D;
class UImage;
class UWidgetTree;
class UDAUISlotButton;
class UDAUITheme;
class UBorder;
class UProgressBar;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAUISlotButtonClicked, UDAUISlotButton*, Button);

/**
 * A button that remembers which slot or row it stands for, so one handler on a panel can serve a whole grid
 * (dynamic delegates cannot carry a payload). Group tells the handler which grid it came from.
 */
UCLASS()
class DAUI_API UDAUISlotButton : public UButton
{
	GENERATED_BODY()

public:
	UDAUISlotButton();

	/** Index in whatever list this button draws (inventory slot, equipment slot, order row). */
	UPROPERTY(Transient)
	int32 Index = INDEX_NONE;

	/** Which grid or list. Each panel defines its own values. */
	UPROPERTY(Transient)
	int32 Group = 0;

	/** Same as OnClicked, but says which button. */
	UPROPERTY(Transient)
	FDAUISlotButtonClicked OnSlotClicked;

	virtual void PostInitProperties() override;

private:
	UFUNCTION()
	void HandleClicked();
};

/**
 * Base for the DarkAge screens. Panels build their own layout in C++ (no Blueprint asset needed to see
 * them), read replicated state from the local player's ADAPlayerState, and only ever call the components'
 * Request* functions, so the server decides everything. Blueprint subclasses may replace the layout by
 * providing their own widget tree; the C++ layout is used only when the tree is empty.
 */
UCLASS(Abstract)
class DAUI_API UDAUIPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Shown in the tab bar. */
	UFUNCTION(BlueprintPure, Category = "DA|UI")
	virtual FText GetTabTitle() const PURE_VIRTUAL(UDAUIPanel::GetTabTitle, return FText::GetEmpty(););

	/** Called when the panel's tab opens; ask the server for fresh data here. */
	virtual void OnPanelShown() {}

	/** Called when the panel's tab closes. */
	virtual void OnPanelHidden() {}

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Build the layout and return its root. Called once, only when the widget tree has no root. */
	virtual UWidget* BuildLayout(UWidgetTree& Tree) PURE_VIRTUAL(UDAUIPanel::BuildLayout, return nullptr;);

	/** The local player's state, or null before it has replicated. */
	ADAPlayerState* GetDAPlayerState() const;
};

/** Layout helpers shared by the panels and HUD. They build ordinary UMG widgets inside a widget tree. */
namespace DAUIBuild
{
	/** The active theme, or null for the plain built-in look. Set by UDAUISubsystem before any screen is built. */
	DAUI_API void SetTheme(const UDAUITheme* Theme);
	DAUI_API const UDAUITheme* GetTheme();

	/** Gives Frame the theme's ornate 9-slice window look, or the built-in gold-rimmed umber panel when unset. */
	DAUI_API void StyleWindow(UBorder* Frame);

	/** Gives Banner the theme's dark vignette header plaque with tarnished-gold hairlines. */
	DAUI_API void StyleBanner(UBorder* Banner);

	/** Safely loads an optional texture or material package only when it exists on disk (never logs missing-package warnings). */
	DAUI_API UTexture2D* TryLoadOptionalTexture(const TCHAR* PackagePath);
	DAUI_API UMaterialInterface* TryLoadOptionalMaterial(const TCHAR* PackagePath);

	/** Which HUD bar a progress bar is, so the theme can skin it. */
	enum class EBar : uint8 { Health, Stamina, Shield, Mana, Posture };
	DAUI_API void StyleBar(UProgressBar* Bar, EBar Kind, const FLinearColor& FallbackFill, bool bWithBackground = true);

	DAUI_API FLinearColor PanelColor();
	DAUI_API FLinearColor SlotColor();
	DAUI_API FLinearColor SelectedColor();
	DAUI_API FLinearColor AccentColor();
	DAUI_API FLinearColor BadColor();
	DAUI_API FLinearColor DimTextColor();
	/** Parchment: the default body text colour on the umber panels. */
	DAUI_API FLinearColor TextColor();
	/** A shade lighter than the panel, for list rows and insets. */
	DAUI_API FLinearColor RowColor();
	/** Muted green for good news (paid, agreed, done). */
	DAUI_API FLinearColor GoodColor();

	/** Body text with subtle dark drop-shadow and accessibility UI text scale. White defaults to parchment TextColor. */
	DAUI_API UTextBlock* Text(UWidgetTree& Tree, const FText& Content, int32 Size = 14, const FLinearColor& Color = FLinearColor::White);

	/** Bold text in the theme's bold font, for headings and names. */
	DAUI_API UTextBlock* BoldText(UWidgetTree& Tree, const FText& Content, int32 Size = 16, const FLinearColor& Color = FLinearColor::White);

	/** A thin gold rule across the full width. */
	DAUI_API UWidget* Divider(UWidgetTree& Tree, float Thickness = 1.f);

	/** A row background (umber inset) with Content inside and some padding. */
	DAUI_API UBorder* Inset(UWidgetTree& Tree, UWidget* Content, const FMargin& Padding = FMargin(8.f, 6.f));

	/** A small boxed key label, such as [E], for prompts and the keybind list. OutLabel lets the caller change the key later. */
	DAUI_API UBorder* KeyCap(UWidgetTree& Tree, const FText& Key, UTextBlock*& OutLabel, int32 Size = 14);

	/** Shows a feedback line: good news in GoodColor, refusals in BadColor. */
	DAUI_API void SetFeedback(UTextBlock* Block, const FText& Message, bool bGood);

	/** A plain button with a text label. */
	DAUI_API UButton* TextButton(UWidgetTree& Tree, const FText& Label, int32 Size = 14);

	/** A slot-style button whose label text is returned through OutLabel so the panel can change it later. */
	DAUI_API UDAUISlotButton* SlotButton(UWidgetTree& Tree, int32 Group, int32 Index, UTextBlock*& OutLabel, float MinWidth = 96.f, float MinHeight = 56.f);

	/** Like SlotButton, with a small icon to the left of the label. The icon starts collapsed; see SetItemIcon. */
	DAUI_API UDAUISlotButton* ItemSlotButton(UWidgetTree& Tree, int32 Group, int32 Index, UImage*& OutIcon, UTextBlock*& OutLabel, float MinWidth = 96.f, float MinHeight = 56.f, float IconSize = 32.f);

	/**
	 * Shows the item's Icon (from its definition) in Image, or collapses Image when the item has none.
	 * Loads the texture synchronously the first time; icons are small and soft-referenced so the server never loads them.
	 */
	DAUI_API void SetItemIcon(UImage* Image, const UObject* WorldContext, FName ItemId, float IconSize = 32.f);

	/** The same for a recipe: its Icon, which the catalog fills with what it makes or a recipe page. */
	DAUI_API void SetRecipeIcon(UImage* Image, const UObject* WorldContext, FName RecipeId, float IconSize = 32.f);

	/** Removes every child of Panel. */
	DAUI_API void Clear(UPanelWidget* Panel);

	/** Tint a button's background (normal, hover and press all use the colour so selection is visible). */
	DAUI_API void SetButtonColor(UButton* Button, const FLinearColor& Color);
}
