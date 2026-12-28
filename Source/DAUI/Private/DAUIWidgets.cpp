// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIWidgets.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "DAPlayerState.h"
#include "DAUISettings.h"
#include "DAUITheme.h"
#include "Engine/Texture2D.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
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

	UTexture2D* TryLoadOptionalTexture(const TCHAR* PackagePath)
	{
		if (!PackagePath || !*PackagePath || !FPackageName::DoesPackageExist(PackagePath))
		{
			return nullptr;
		}
		return LoadObject<UTexture2D>(nullptr, PackagePath);
	}

	UMaterialInterface* TryLoadOptionalMaterial(const TCHAR* PackagePath)
	{
		if (!PackagePath || !*PackagePath || !FPackageName::DoesPackageExist(PackagePath))
		{
			return nullptr;
		}
		return LoadObject<UMaterialInterface>(nullptr, PackagePath);
	}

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
			FLinearColor Edge = AccentColor();
			Edge.A = 0.45f;
			Frame->SetBrush(FSlateRoundedBoxBrush(PanelColor(), 6.f, Edge, 1.5f));
			Frame->SetBrushColor(FLinearColor::White);
		}
	}

	void StyleBanner(UBorder* Banner)
	{
		if (!Banner)
		{
			return;
		}
		const UDAUITheme* Theme = GetTheme();
		if (Theme && UDAUITheme::IsSet(Theme->HeaderBanner))
		{
			Banner->SetBrush(Theme->HeaderBanner);
			Banner->SetBrushColor(FLinearColor::White);
			return;
		}
		if (UTexture2D* KitFade = TryLoadOptionalTexture(TEXT("/Game/_rainstoryRPGUI/UI/V1/Textures/T_Fade")))
		{
			FSlateBrush Brush;
			Brush.SetResourceObject(KitFade);
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.TintColor = FSlateColor(FLinearColor(0.055f, 0.040f, 0.028f, 0.90f));
			Banner->SetBrush(Brush);
			Banner->SetBrushColor(FLinearColor::White);
			return;
		}
		FLinearColor Edge = AccentColor();
		Edge.A = 0.35f;
		Banner->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.040f, 0.028f, 0.019f, 0.88f), 4.f, Edge, 1.f));
		Banner->SetBrushColor(FLinearColor::White);
	}

	void StyleBar(UProgressBar* Bar, EBar Kind, const FLinearColor& FallbackFill, bool bWithBackground)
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
			case EBar::Posture: Fill = UDAUITheme::IsSet(Theme->PostureFill) ? &Theme->PostureFill : &Theme->StaminaFill; break;
			case EBar::Shield:  Fill = &Theme->ShieldFill; break;
			case EBar::Mana:    Fill = &Theme->ManaFill; break;
			}
		}

		FProgressBarStyle Style = FProgressBarStyle::GetDefault();
		if (!bWithBackground)
		{
			FSlateBrush TransparentBrush;
			TransparentBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
			TransparentBrush.TintColor = FSlateColor(FLinearColor::Transparent);
			Style.BackgroundImage = TransparentBrush;
		}
		else if (Theme && UDAUITheme::IsSet(Theme->BarBackground))
		{
			Style.BackgroundImage = Theme->BarBackground;
		}
		else
		{
			FLinearColor Rim = AccentColor();
			Rim.A = 0.25f;
			Style.BackgroundImage = FSlateRoundedBoxBrush(FLinearColor(0.028f, 0.020f, 0.015f, 0.92f), 2.f, Rim, 1.f);
		}

		if (Theme && Fill && UDAUITheme::IsSet(*Fill))
		{
			Style.FillImage = *Fill;
			Bar->SetWidgetStyle(Style);
			Bar->SetFillColorAndOpacity(FLinearColor::White);
		}
		else
		{
			Bar->SetWidgetStyle(Style);
			Bar->SetFillColorAndOpacity(FallbackFill);
		}
	}

	// Dark-iron & warm umber panels, parchment text, tarnished gold accents.
	FLinearColor PanelColor() { return FLinearColor(0.048f, 0.034f, 0.023f, 0.96f); }
	FLinearColor RowColor() { return FLinearColor(0.092f, 0.064f, 0.043f, 0.96f); }
	FLinearColor SlotColor() { return FLinearColor(0.135f, 0.095f, 0.062f, 1.f); }
	FLinearColor SelectedColor() { return FLinearColor(0.58f, 0.41f, 0.12f, 1.f); }
	FLinearColor AccentColor() { return FLinearColor(0.87f, 0.70f, 0.32f, 1.f); }
	FLinearColor BadColor() { return FLinearColor(0.86f, 0.28f, 0.20f, 1.f); }
	FLinearColor GoodColor() { return FLinearColor(0.58f, 0.80f, 0.42f, 1.f); }
	FLinearColor DimTextColor() { return FLinearColor(0.64f, 0.58f, 0.48f, 1.f); }
	FLinearColor TextColor() { return FLinearColor(0.94f, 0.89f, 0.78f, 1.f); }

	namespace
	{
		UTextBlock* MakeText(UWidgetTree& Tree, const FText& Content, int32 Size, const FLinearColor& Color, bool bBold)
		{
			UTextBlock* Block = Tree.ConstructWidget<UTextBlock>();
			Block->SetText(Content);
			const UDAUISettings* Settings = GetDefault<UDAUISettings>();
			const float Scale = Settings ? FMath::Clamp(Settings->UiTextScale, 0.85f, 1.50f) : 1.0f;
			const int32 ScaledSize = FMath::Max(8, FMath::RoundToInt(static_cast<float>(Size) * Scale));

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
				Font.Size = ScaledSize;
				Block->SetFont(Font);
			}
			else
			{
				Block->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", ScaledSize));
			}
			Block->SetColorAndOpacity(FSlateColor(Color.Equals(FLinearColor::White) ? TextColor() : Color));
			Block->SetShadowOffset(FVector2D(1.0, 1.0));
			Block->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.74f));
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
		Gold.A = 0.50f;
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
			Edge.A = 0.16f;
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
		UBorder* Edge = Tree.ConstructWidget<UBorder>();
		FLinearColor Rim = AccentColor();
		Rim.A = 0.92f;
		Edge->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.06f, 0.042f, 0.028f, 0.96f), 3.f, Rim, 1.2f));
		Edge->SetPadding(FMargin(6.f, 1.5f));
		Edge->SetHorizontalAlignment(HAlign_Center);
		OutLabel = BoldText(Tree, Key, Size, AccentColor());
		Edge->AddChild(OutLabel);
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
		const UDAUITheme* Theme = GetTheme();
		if (Theme && Theme->HasSlotBrushes())
		{
			const bool bSelected = Color.Equals(SelectedColor(), 0.02f);
			FButtonStyle Style = Button->GetStyle();
			Style.Normal = (bSelected && UDAUITheme::IsSet(Theme->SlotSelected)) ? Theme->SlotSelected : Theme->SlotNormal;
			Style.Hovered = (bSelected && UDAUITheme::IsSet(Theme->SlotSelected))
				? Theme->SlotSelected
				: (UDAUITheme::IsSet(Theme->SlotHovered) ? Theme->SlotHovered : Style.Normal);
			Style.Pressed = UDAUITheme::IsSet(Theme->SlotPressed) ? Theme->SlotPressed : Style.Normal;

			FSlateBrush DisabledBrush = Theme->SlotNormal;
			DisabledBrush.TintColor = FSlateColor(FLinearColor(0.55f, 0.52f, 0.48f, 0.42f));
			Style.Disabled = DisabledBrush;
			Style.NormalPadding = FMargin(10.f, 4.f);
			Style.PressedPadding = FMargin(10.f, 5.f, 10.f, 3.f);
			Button->SetStyle(Style);
			Button->SetBackgroundColor(FLinearColor::White);
			return;
		}
		const FLinearColor Hover = FLinearColor::LerpUsingHSV(Color, AccentColor(), 0.18f);
		const FLinearColor Press = Color * FLinearColor(0.75f, 0.75f, 0.75f, 1.f);
		FLinearColor Edge = AccentColor();
		Edge.A = 0.28f;
		FLinearColor Disabled = Color;
		Disabled.A = 0.42f;
		FButtonStyle Style = Button->GetStyle();
		Style.Normal = FSlateRoundedBoxBrush(Color, 3.f, Edge, 1.f);
		Style.Hovered = FSlateRoundedBoxBrush(Hover, 3.f, AccentColor(), 1.f);
		Style.Pressed = FSlateRoundedBoxBrush(Press, 3.f, AccentColor(), 1.f);
		Style.Disabled = FSlateRoundedBoxBrush(Disabled, 3.f, FLinearColor::Transparent, 0.f);
		Style.NormalPadding = FMargin(10.f, 4.f);
		Style.PressedPadding = FMargin(10.f, 5.f, 10.f, 3.f);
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
		Row->AddChildToHorizontalBox(OutIcon)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));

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
