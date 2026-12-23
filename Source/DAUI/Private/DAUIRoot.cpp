// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIRoot.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "DAPlayerState.h"
#include "DAUI.h"
#include "DAUIBankPanel.h"
#include "DAUIBountyPanel.h"
#include "DAUICharacterPanel.h"
#include "DAUIFormat.h"
#include "DAUIHirePanel.h"
#include "DAUIJobBoardPanel.h"
#include "DAUIMapPanel.h"
#include "DAUIMarketPanel.h"
#include "DAUIQuestPanel.h"
#include "DAUISettingsPanel.h"
#include "DAUIStallPanel.h"
#include "DAUITheme.h"
#include "DAUIWidgets.h"
#include "Economy/DAWalletComponent.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "DAUIRoot"

UDAUIRoot::UDAUIRoot(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PanelClasses = {
		UDAUICharacterPanel::StaticClass(),
		UDAUIQuestPanel::StaticClass(),
		UDAUIMarketPanel::StaticClass(),
		UDAUIStallPanel::StaticClass(),
		UDAUIBankPanel::StaticClass(),
		UDAUIMapPanel::StaticClass(),
		UDAUIBountyPanel::StaticClass(),
		UDAUIJobBoardPanel::StaticClass(),
		UDAUIHirePanel::StaticClass(),
		UDAUISettingsPanel::StaticClass()
	};
}

TSharedRef<SWidget> UDAUIRoot::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Panels.Reset();
		TabButtons.Reset();

		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>();
		DAUIBuild::StyleWindow(Frame);
		Frame->SetPadding(FMargin(16.f));
		Frame->SetHorizontalAlignment(HAlign_Center);
		Frame->SetVerticalAlignment(VAlign_Center);

		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetMinDesiredWidth(900.f);
		Size->SetMinDesiredHeight(560.f);
		Frame->AddChild(Size);

		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		Size->AddChild(Column);

		// Tab bar and coin readout.
		UHorizontalBox* Bar = WidgetTree->ConstructWidget<UHorizontalBox>();
		Column->AddChildToVerticalBox(Bar)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

		Switcher = WidgetTree->ConstructWidget<UWidgetSwitcher>();

		for (const TSubclassOf<UDAUIPanel>& PanelClass : PanelClasses)
		{
			if (!PanelClass)
			{
				continue;
			}
			UDAUIPanel* Panel = CreateWidget<UDAUIPanel>(GetOwningPlayer(), PanelClass);
			if (!Panel)
			{
				continue;
			}
			const int32 TabIndex = Panels.Add(Panel);
			Switcher->AddChild(Panel);

			UTextBlock* Label = nullptr;
			UDAUISlotButton* Tab = DAUIBuild::SlotButton(*WidgetTree, 0, TabIndex, Label, 96.f, 32.f);
			Label->SetText(Panel->GetTabTitle());
			Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 14));
			Label->SetJustification(ETextJustify::Center);
			if (const UDAUITheme* Theme = DAUIBuild::GetTheme())
			{
				if (Theme->HasFont(Theme->BoldFont))
				{
					FSlateFontInfo Font = Theme->BoldFont;
					Font.Size = 14;
					Label->SetFont(Font);
				}
			}
			Tab->OnSlotClicked.AddDynamic(this, &UDAUIRoot::HandleTabClicked);
			TabButtons.Add(Tab);
			Bar->AddChildToHorizontalBox(Tab)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		}

		USpacer* Spacer = WidgetTree->ConstructWidget<USpacer>();
		Bar->AddChildToHorizontalBox(Spacer)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		CoinText = DAUIBuild::Text(*WidgetTree, FText::GetEmpty(), 16, DAUIBuild::AccentColor());
		Bar->AddChildToHorizontalBox(CoinText)->SetVerticalAlignment(VAlign_Center);

		Column->AddChildToVerticalBox(DAUIBuild::Divider(*WidgetTree))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		Column->AddChildToVerticalBox(Switcher)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UTextBlock* Hint = DAUIBuild::Text(*WidgetTree,
			LOCTEXT("Hint", "Esc closes  -  press a screen's key again to close it  -  change keys in Settings"), 11, DAUIBuild::DimTextColor());
		Column->AddChildToVerticalBox(Hint)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

		WidgetTree->RootWidget = Frame;
	}
	return Super::RebuildWidget();
}

void UDAUIRoot::NativeConstruct()
{
	Super::NativeConstruct();

	if (ADAPlayerState* PlayerState = GetOwningPlayerState<ADAPlayerState>())
	{
		if (UDAWalletComponent* Wallet = PlayerState->GetWalletComponent())
		{
			if (!bCoinsBound)
			{
				Wallet->OnCoinsChanged.AddDynamic(this, &UDAUIRoot::HandleCoinsChanged);
				bCoinsBound = true;
			}
		}
	}
	RefreshCoins();
	if (CurrentTab == INDEX_NONE)
	{
		ShowTab(0);
	}
}

void UDAUIRoot::NativeDestruct()
{
	if (bCoinsBound)
	{
		if (ADAPlayerState* PlayerState = GetOwningPlayerState<ADAPlayerState>())
		{
			if (UDAWalletComponent* Wallet = PlayerState->GetWalletComponent())
			{
				Wallet->OnCoinsChanged.RemoveDynamic(this, &UDAUIRoot::HandleCoinsChanged);
			}
		}
		bCoinsBound = false;
	}
	Super::NativeDestruct();
}

void UDAUIRoot::ShowTab(int32 Index)
{
	if (Panels.IsEmpty() || !Switcher)
	{
		return;
	}
	Index = FMath::Clamp(Index, 0, Panels.Num() - 1);
	if (CurrentTab != INDEX_NONE && CurrentTab != Index && Panels.IsValidIndex(CurrentTab))
	{
		Panels[CurrentTab]->OnPanelHidden();
	}
	CurrentTab = Index;
	Switcher->SetActiveWidgetIndex(Index);
	for (int32 i = 0; i < TabButtons.Num(); ++i)
	{
		DAUIBuild::SetButtonColor(TabButtons[i], i == Index ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
	}
	Panels[Index]->OnPanelShown();
	RefreshCoins();
}

int32 UDAUIRoot::FindTabByClass(const UClass* PanelClass) const
{
	if (!PanelClass)
	{
		return INDEX_NONE;
	}
	for (int32 i = 0; i < Panels.Num(); ++i)
	{
		if (Panels[i] && Panels[i]->IsA(PanelClass))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

UDAUIPanel* UDAUIRoot::GetPanel(int32 Index) const
{
	return Panels.IsValidIndex(Index) ? Panels[Index].Get() : nullptr;
}

void UDAUIRoot::PlayOpen()
{
	OpenFade = 0.f;
	SetRenderOpacity(0.f);
}

void UDAUIRoot::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (OpenFade < 1.f)
	{
		constexpr float FadeSeconds = 0.12f;
		OpenFade = FMath::Min(1.f, OpenFade + InDeltaTime / FadeSeconds);
		SetRenderOpacity(OpenFade);
	}
}

void UDAUIRoot::NotifyClosed()
{
	if (Panels.IsValidIndex(CurrentTab))
	{
		Panels[CurrentTab]->OnPanelHidden();
	}
}

void UDAUIRoot::HandleTabClicked(UDAUISlotButton* Button)
{
	if (Button)
	{
		ShowTab(Button->Index);
	}
}

void UDAUIRoot::HandleCoinsChanged(int64 /*NewCoins*/)
{
	RefreshCoins();
}

void UDAUIRoot::RefreshCoins()
{
	if (!CoinText)
	{
		return;
	}
	const ADAPlayerState* PlayerState = GetOwningPlayerState<ADAPlayerState>();
	const UDAWalletComponent* Wallet = PlayerState ? PlayerState->GetWalletComponent() : nullptr;
	CoinText->SetText(Wallet
		? FText::Format(LOCTEXT("Purse", "Purse: {0}"), DAUIFormat::Coins(Wallet->GetCoins()))
		: FText::GetEmpty());
}

#undef LOCTEXT_NAMESPACE
