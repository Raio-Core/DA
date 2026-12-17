// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIWidgets.h"

#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "DAPlayerState.h"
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
		Block->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		Block->SetColorAndOpacity(FSlateColor(Color));
		return Block;
	}

	void SetButtonColor(UButton* Button, const FLinearColor& Color)
	{
		if (Button)
		{
			Button->SetBackgroundColor(Color);
		}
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

	void Clear(UPanelWidget* Panel)
	{
		if (Panel)
		{
			Panel->ClearChildren();
		}
	}
}
