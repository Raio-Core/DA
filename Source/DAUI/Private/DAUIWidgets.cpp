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
			Frame->SetBrushColor(PanelColor());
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

	FLinearColor PanelColor() { return FLinearColor(0.03f, 0.03f, 0.04f, 0.92f); }
	FLinearColor SlotColor() { return FLinearColor(0.12f, 0.12f, 0.14f, 1.f); }
	FLinearColor SelectedColor() { return FLinearColor(0.55f, 0.38f, 0.10f, 1.f); }
	FLinearColor AccentColor() { return FLinearColor(0.85f, 0.68f, 0.30f, 1.f); }
	FLinearColor BadColor() { return FLinearColor(0.85f, 0.25f, 0.2f, 1.f); }
	FLinearColor DimTextColor() { return FLinearColor(0.6f, 0.6f, 0.62f, 1.f); }

	UTextBlock* Text(UWidgetTree& Tree, const FText& Content, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* Block = Tree.ConstructWidget<UTextBlock>();
		Block->SetText(Content);
		const UDAUITheme* Theme = GetTheme();
		if (Theme && Theme->HasFont(Theme->BodyFont))
		{
			FSlateFontInfo Font = Theme->BodyFont;
			Font.Size = Size;
			Block->SetFont(Font);
		}
		else
		{
			Block->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		}
		Block->SetColorAndOpacity(FSlateColor(Color));
		return Block;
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
		Button->SetBackgroundColor(Color);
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

	void SetItemIcon(UImage* Image, const UObject* WorldContext, FName ItemId, float IconSize)
	{
		if (!Image)
		{
			return;
		}
		UTexture2D* Texture = nullptr;
		if (!ItemId.IsNone())
		{
			if (const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(WorldContext))
			{
				if (const UDAItemDefinition* Def = Catalog->FindItemDefinition(ItemId))
				{
					Texture = Def->Icon.LoadSynchronous();
				}
			}
		}
		if (Texture)
		{
			Image->SetBrushFromTexture(Texture);
			Image->SetDesiredSizeOverride(FVector2D(IconSize, IconSize));
			Image->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			Image->SetVisibility(ESlateVisibility::Collapsed);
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
