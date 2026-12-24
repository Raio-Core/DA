// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIWidgets.h"

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/ProgressBar.h"
#include "DAPlayerState.h"
#include "DAUITheme.h"
#include "Engine/Texture2D.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"

UDAUISlotButton::UDAUISlotButton()
{
}

void UDAUISlotButton::PostInitProperties()
{
	Super::PostInitProperties();
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		OnClicked.AddUniqueDynamic(this, &UDAUISlotButton::HandleClicked);
	}
}

void UDAUISlotButton::HandleClicked()
{
	OnSlotClicked.Broadcast(this);
}

TSharedRef<SWidget> UDAUIPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		WidgetTree->RootWidget = BuildLayout(*WidgetTree);
	}
	return Super::RebuildWidget();
}

ADAPlayerState* UDAUIPanel::GetDAPlayerState() const
{
	return GetOwningPlayerState<ADAPlayerState>();
}

namespace DAUIBuild
{
	namespace
	{
		TWeakObjectPtr<const UDAUITheme> ActiveTheme;
	}

	void SetTheme(const UDAUITheme* Theme) { ActiveTheme = Theme; }
	const UDAUITheme* GetTheme() { return ActiveTheme.Get(); }

	void StyleWindow(UBorder* Frame)
	{
		if (!Frame)
		{
			return;
		}
		const UDAUITheme* Theme = GetTheme();
		if (Theme && UDAUITheme::IsSet(Theme->WindowFrame))
		{
			Frame->SetBrush(Theme->WindowFrame);
			Frame->SetBrushColor(FLinearColor::White);
		}
		else
		{
			// Built-in look: rounded umber panel with a faint gold edge.
			FLinearColor Edge = AccentColor();
			Edge.A = 0.35f;
			Frame->SetBrush(FSlateRoundedBoxBrush(PanelColor(), 6.f, Edge, 1.5f));
			Frame->SetBrushColor(FLinearColor::White);
		}
	}

	void StyleBar(UProgressBar* Bar, EBar Kind, const FLinearColor& FallbackFill)
	{
		if (!Bar)
		{
			return;
		}
		const UDAUITheme* Theme = GetTheme();
		const FSlateBrush* Fill = nullptr;
		if (Theme)
		{
			switch (Kind)
			{
			case EBar::Health:  Fill = &Theme->HealthFill; break;
			case EBar::Stamina: Fill = &Theme->StaminaFill; break;
			case EBar::Shield:  Fill = &Theme->ShieldFill; break;
			case EBar::Mana:    Fill = &Theme->ManaFill; break;
			}
		}
		if (Theme && Fill && UDAUITheme::IsSet(*Fill))
		{
			FProgressBarStyle Style = FProgressBarStyle::GetDefault();
			Style.FillImage = *Fill;
			if (UDAUITheme::IsSet(Theme->BarBackground))
			{
				Style.BackgroundImage = Theme->BarBackground;
			}
			Bar->SetWidgetStyle(Style);
			Bar->SetFillColorAndOpacity(FLinearColor::White);
		}
		else
		{
			Bar->SetFillColorAndOpacity(FallbackFill);
		}
	}

	// The built-in look: dark umber panels, parchment text, tarnished gold accents. A theme asset replaces the
	// brushes and fonts; these colours still tint text and mark selection.
	FLinearColor PanelColor() { return FLinearColor(0.045f, 0.030f, 0.020f, 0.94f); }
	FLinearColor RowColor() { return FLinearColor(0.090f, 0.062f, 0.040f, 0.95f); }
	FLinearColor SlotColor() { return FLinearColor(0.140f, 0.095f, 0.060f, 1.f); }
	FLinearColor SelectedColor() { return FLinearColor(0.55f, 0.38f, 0.10f, 1.f); }
	FLinearColor AccentColor() { return FLinearColor(0.85f, 0.68f, 0.30f, 1.f); }
	FLinearColor BadColor() { return FLinearColor(0.85f, 0.30f, 0.22f, 1.f); }
	FLinearColor GoodColor() { return FLinearColor(0.62f, 0.78f, 0.42f, 1.f); }
	FLinearColor DimTextColor() { return FLinearColor(0.62f, 0.56f, 0.46f, 1.f); }
	FLinearColor TextColor() { return FLinearColor(0.93f, 0.88f, 0.76f, 1.f); }

	namespace
	{
		UTextBlock* MakeText(UWidgetTree& Tree, const FText& Content, int32 Size, const FLinearColor& Color, bool bBold)
		{
			UTextBlock* Block = Tree.ConstructWidget<UTextBlock>();
			Block->SetText(Content);
			const UDAUITheme* Theme = GetTheme();
			const FSlateFontInfo* ThemeFont = nullptr;
			if (Theme)
			{
				if (bBold && Theme->HasFont(Theme->BoldFont))
				{
					ThemeFont = &Theme->BoldFont;
				}
				else if (Theme->HasFont(Theme->BodyFont))
				{
					ThemeFont = &Theme->BodyFont;
				}
			}
			if (ThemeFont)
			{
				FSlateFontInfo Font = *ThemeFont;
				Font.Size = Size;
				Block->SetFont(Font);
			}
			else
			{
				Block->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
			}
			// White is the "no colour given" default; draw it as parchment so plain text matches the theme.
			Block->SetColorAndOpacity(FSlateColor(Color.Equals(FLinearColor::White) ? TextColor() : Color));
			return Block;
		}
	}

	UTextBlock* Text(UWidgetTree& Tree, const FText& Content, int32 Size, const FLinearColor& Color)
	{
		return MakeText(Tree, Content, Size, Color, false);
	}

	UTextBlock* BoldText(UWidgetTree& Tree, const FText& Content, int32 Size, const FLinearColor& Color)
	{
		return MakeText(Tree, Content, Size, Color, true);
	}

	UWidget* Divider(UWidgetTree& Tree, float Thickness)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		Box->SetHeightOverride(Thickness);
		UBorder* Line = Tree.ConstructWidget<UBorder>();
		FLinearColor Gold = AccentColor();
		Gold.A = 0.45f;
		Line->SetBrushColor(Gold);
		Box->AddChild(Line);
		return Box;
	}

	UBorder* Inset(UWidgetTree& Tree, UWidget* Content, const FMargin& Padding)
	{
		UBorder* Frame = Tree.ConstructWidget<UBorder>();
		const UDAUITheme* Theme = GetTheme();
		if (Theme && Theme->HasSlotBrushes())
		{
			Frame->SetBrush(Theme->SlotNormal);
			Frame->SetBrushColor(FLinearColor::White);
		}
		else
		{
			FLinearColor Edge = AccentColor();
			Edge.A = 0.12f;
			Frame->SetBrush(FSlateRoundedBoxBrush(RowColor(), 4.f, Edge, 1.f));
			Frame->SetBrushColor(FLinearColor::White);
		}
		Frame->SetPadding(Padding);
		if (Content)
		{
			Frame->AddChild(Content);
		}
		return Frame;
	}

	UBorder* KeyCap(UWidgetTree& Tree, const FText& Key, UTextBlock*& OutLabel, int32 Size)
	{
		// Gold edge around a dark face: an outer border in gold with a 1px gap, the inner face in umber.
		UBorder* Edge = Tree.ConstructWidget<UBorder>();
		Edge->SetBrushColor(AccentColor());
		Edge->SetPadding(FMargin(1.f));
		UBorder* Face = Tree.ConstructWidget<UBorder>();
		Face->SetBrushColor(FLinearColor(0.07f, 0.045f, 0.03f, 1.f));
		Face->SetPadding(FMargin(7.f, 2.f));
		Face->SetHorizontalAlignment(HAlign_Center);
		OutLabel = BoldText(Tree, Key, Size, AccentColor());
		Face->AddChild(OutLabel);
		Edge->AddChild(Face);
		return Edge;
	}

	void SetFeedback(UTextBlock* Block, const FText& Message, bool bGood)
	{
		if (Block)
		{
			Block->SetText(Message);
			Block->SetColorAndOpacity(FSlateColor(bGood ? GoodColor() : BadColor()));
		}
	}

	void SetButtonColor(UButton* Button, const FLinearColor& Color)
	{
		if (!Button)
		{
			return;
		}
		// With a theme, the colour only says "selected or not": the kit's own brushes do the drawing.
		const UDAUITheme* Theme = GetTheme();
		if (Theme && Theme->HasSlotBrushes())
		{
			const bool bSelected = Color.Equals(SelectedColor());
			FButtonStyle Style = Button->GetStyle();
			Style.Normal = (bSelected && UDAUITheme::IsSet(Theme->SlotSelected)) ? Theme->SlotSelected : Theme->SlotNormal;
			Style.Hovered = UDAUITheme::IsSet(Theme->SlotHovered) ? Theme->SlotHovered : Style.Normal;
			Style.Pressed = UDAUITheme::IsSet(Theme->SlotPressed) ? Theme->SlotPressed : Style.Normal;
			Button->SetStyle(Style);
			Button->SetBackgroundColor(FLinearColor::White);
			return;
		}
		// Built-in look: rounded fill in Color, lighter with a gold edge on hover, darker when pressed, faded when disabled.
		const FLinearColor Hover = FLinearColor::LerpUsingHSV(Color, AccentColor(), 0.18f);
		const FLinearColor Press = Color * FLinearColor(0.75f, 0.75f, 0.75f, 1.f);
		FLinearColor Edge = AccentColor();
		Edge.A = 0.25f;
		FLinearColor Disabled = Color;
		Disabled.A = 0.45f;
		FButtonStyle Style = Button->GetStyle();
		Style.Normal = FSlateRoundedBoxBrush(Color, 3.f, Edge, 1.f);
		Style.Hovered = FSlateRoundedBoxBrush(Hover, 3.f, AccentColor(), 1.f);
		Style.Pressed = FSlateRoundedBoxBrush(Press, 3.f, AccentColor(), 1.f);
		Style.Disabled = FSlateRoundedBoxBrush(Disabled, 3.f, FLinearColor::Transparent, 0.f);
		Style.NormalPadding = FMargin(8.f, 3.f);
		Style.PressedPadding = FMargin(8.f, 4.f, 8.f, 2.f);
		Button->SetStyle(Style);
		Button->SetBackgroundColor(FLinearColor::White);
	}

	UButton* TextButton(UWidgetTree& Tree, const FText& Label, int32 Size)
	{
		UButton* Button = Tree.ConstructWidget<UButton>();
		SetButtonColor(Button, SlotColor());
		Button->AddChild(Text(Tree, Label, Size));
		return Button;
	}

	UDAUISlotButton* SlotButton(UWidgetTree& Tree, int32 Group, int32 Index, UTextBlock*& OutLabel, float MinWidth, float MinHeight)
	{
		UDAUISlotButton* Button = Tree.ConstructWidget<UDAUISlotButton>();
		Button->Group = Group;
		Button->Index = Index;
		SetButtonColor(Button, SlotColor());

		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		Box->SetMinDesiredWidth(MinWidth);
		Box->SetMinDesiredHeight(MinHeight);
		OutLabel = Text(Tree, FText::GetEmpty(), 12);
		OutLabel->SetAutoWrapText(true);
		Box->AddChild(OutLabel);
		Button->AddChild(Box);
		return Button;
	}

	UDAUISlotButton* ItemSlotButton(UWidgetTree& Tree, int32 Group, int32 Index, UImage*& OutIcon, UTextBlock*& OutLabel, float MinWidth, float MinHeight, float IconSize)
	{
		UDAUISlotButton* Button = Tree.ConstructWidget<UDAUISlotButton>();
		Button->Group = Group;
		Button->Index = Index;
		SetButtonColor(Button, SlotColor());

		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		Box->SetMinDesiredWidth(MinWidth);
		Box->SetMinDesiredHeight(MinHeight);
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();

		OutIcon = Tree.ConstructWidget<UImage>();
		OutIcon->SetDesiredSizeOverride(FVector2D(IconSize, IconSize));
		OutIcon->SetVisibility(ESlateVisibility::Collapsed);
		Row->AddChildToHorizontalBox(OutIcon)->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));

		OutLabel = Text(Tree, FText::GetEmpty(), 12);
		OutLabel->SetAutoWrapText(true);
		UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(OutLabel);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		Box->AddChild(Row);
		Button->AddChild(Box);
		return Button;
	}

	namespace
	{
		/** Shows Texture in Image at IconSize, or collapses Image when there is none. */
		void ShowIcon(UImage& Image, UTexture2D* Texture, float IconSize)
		{
			if (Texture)
			{
				Image.SetBrushFromTexture(Texture);
				Image.SetDesiredSizeOverride(FVector2D(IconSize, IconSize));
				Image.SetVisibility(ESlateVisibility::HitTestInvisible);
			}
			else
			{
				Image.SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}

	void SetItemIcon(UImage* Image, const UObject* WorldContext, FName ItemId, float IconSize)
	{
		if (Image)
		{
			const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(WorldContext);
			const UDAItemDefinition* Def = Catalog && !ItemId.IsNone() ? Catalog->FindItemDefinition(ItemId) : nullptr;
			ShowIcon(*Image, Def ? Def->Icon.LoadSynchronous() : nullptr, IconSize);
		}
	}

	void SetRecipeIcon(UImage* Image, const UObject* WorldContext, FName RecipeId, float IconSize)
	{
		if (Image)
		{
			const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(WorldContext);
			const UDARecipeDefinition* Def = Catalog && !RecipeId.IsNone() ? Catalog->FindRecipeDefinition(RecipeId) : nullptr;
			ShowIcon(*Image, Def ? Def->Icon.LoadSynchronous() : nullptr, IconSize);
		}
	}

	void Clear(UPanelWidget* Panel)
	{
		if (Panel)
		{
			Panel->ClearChildren();
		}
	}
}
