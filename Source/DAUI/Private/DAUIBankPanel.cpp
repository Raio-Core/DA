// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUIBankPanel.h"

#include "Bank/DABankVault.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Loop/DAUILoopText.h"

#define LOCTEXT_NAMESPACE "DAUIBankPanel"

FText UDAUIBankPanel::GetTabTitle() const
{
	return LOCTEXT("TabTitle", "Bank");
}

UWidget* UDAUIBankPanel::BuildLayout(UWidgetTree& Tree)
{
	UVerticalBox* Root = Tree.ConstructWidget<UVerticalBox>();

	// Top bar: coin summary and quick coin transfer.
	UHorizontalBox* TopBar = Tree.ConstructWidget<UHorizontalBox>();
	Root->AddChildToVerticalBox(TopBar)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	CoinSummaryText = DAUIBuild::BoldText(Tree, LOCTEXT("CoinSummary", "Purse: 0  |  Vault: 0"), 15, DAUIBuild::AccentColor());
	TopBar->AddChildToHorizontalBox(CoinSummaryText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	DepositCoinButton = DAUIBuild::TextButton(Tree, LOCTEXT("DepositCoin", "Deposit 10 Coin"), 13);
	DepositCoinButton->OnClicked.AddDynamic(this, &UDAUIBankPanel::HandleDepositCoinsClicked);
	TopBar->AddChildToHorizontalBox(DepositCoinButton)->SetPadding(FMargin(8.f, 0.f, 4.f, 0.f));

	WithdrawCoinButton = DAUIBuild::TextButton(Tree, LOCTEXT("WithdrawCoin", "Withdraw 10 Coin"), 13);
	WithdrawCoinButton->OnClicked.AddDynamic(this, &UDAUIBankPanel::HandleWithdrawCoinsClicked);
	TopBar->AddChildToHorizontalBox(WithdrawCoinButton);

	Root->AddChildToVerticalBox(DAUIBuild::Divider(Tree))->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	UHorizontalBox* Columns = Tree.ConstructWidget<UHorizontalBox>();
	Root->AddChildToVerticalBox(Columns)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Left: Player Bag (click item to deposit 1).
	UVerticalBox* LeftCol = Tree.ConstructWidget<UVerticalBox>();
	Columns->AddChildToHorizontalBox(LeftCol)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LeftCol->AddChildToVerticalBox(DAUIBuild::BoldText(Tree, LOCTEXT("BagHeader", "Your Pack (Click to Deposit)"), 14, DAUIBuild::AccentColor()));
	UScrollBox* BagScroll = Tree.ConstructWidget<UScrollBox>();
	BagList = Tree.ConstructWidget<UVerticalBox>();
	BagScroll->AddChild(BagList);
	LeftCol->AddChildToVerticalBox(BagScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Right: Town Vault (click item to withdraw 1).
	UVerticalBox* RightCol = Tree.ConstructWidget<UVerticalBox>();
	UHorizontalBoxSlot* RightSlot = Columns->AddChildToHorizontalBox(RightCol);
	RightSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	RightSlot->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));
	RightCol->AddChildToVerticalBox(DAUIBuild::BoldText(Tree, LOCTEXT("VaultHeader", "Town Vault (Click to Withdraw)"), 14, DAUIBuild::AccentColor()));
	UScrollBox* VaultScroll = Tree.ConstructWidget<UScrollBox>();
	VaultList = Tree.ConstructWidget<UVerticalBox>();
	VaultScroll->AddChild(VaultList);
	RightCol->AddChildToVerticalBox(VaultScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 13);
	Root->AddChildToVerticalBox(FeedbackText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	return Root;
}

void UDAUIBankPanel::NativeConstruct()
{
	Super::NativeConstruct();
	BindBankUpdates();
	Redraw();
}

void UDAUIBankPanel::NativeDestruct()
{
	UnbindBankUpdates();
	Super::NativeDestruct();
}

void UDAUIBankPanel::OnPanelShown()
{
	BindBankUpdates();
	Redraw();
}

void UDAUIBankPanel::BindBankUpdates()
{
	ADAPlayerState* PS = GetDAPlayerState();
	UDABankComponent* Bank = PS ? PS->GetBankComponent() : nullptr;
	if (BoundBank.Get() == Bank)
	{
		return;
	}
	UnbindBankUpdates();
	if (Bank)
	{
		BoundBank = Bank;
		BankChangedHandle = Bank->OnBankChanged.AddWeakLambda(this, [this]()
		{
			Redraw();
		});
	}
}

void UDAUIBankPanel::UnbindBankUpdates()
{
	if (UDABankComponent* Bank = BoundBank.Get())
	{
		Bank->OnBankChanged.Remove(BankChangedHandle);
	}
	BoundBank.Reset();
	BankChangedHandle.Reset();
}

bool UDAUIBankPanel::EnsureVaultInReach() const
{
	const ADAPlayerState* PS = GetDAPlayerState();
	const APawn* Pawn = PS ? PS->GetPawn() : nullptr;
	if (!Pawn || !ADABankVault::FindVaultInReach(*Pawn))
	{
		if (FeedbackText)
		{
			FeedbackText->SetText(LOCTEXT("NeedVault", "Move closer to a Town Bank Vault to deposit or withdraw."));
		}
		return false;
	}
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::GetEmpty());
	}
	return true;
}

void UDAUIBankPanel::HandleBagSlotClicked(UDAUISlotButton* Button)
{
	if (!EnsureVaultInReach())
	{
		return;
	}
	ADAPlayerState* PS = GetDAPlayerState();
	UDABankComponent* Bank = PS ? PS->GetBankComponent() : nullptr;
	if (Bank && Button && BagItems.IsValidIndex(Button->Index))
	{
		Bank->RequestDepositItem(BagItems[Button->Index], 1);
		Redraw();
	}
}

void UDAUIBankPanel::HandleVaultSlotClicked(UDAUISlotButton* Button)
{
	if (!EnsureVaultInReach())
	{
		return;
	}
	ADAPlayerState* PS = GetDAPlayerState();
	UDABankComponent* Bank = PS ? PS->GetBankComponent() : nullptr;
	if (Bank && Button && VaultItems.IsValidIndex(Button->Index))
	{
		Bank->RequestWithdrawItem(VaultItems[Button->Index], 1);
		Redraw();
	}
}

void UDAUIBankPanel::HandleDepositCoinsClicked()
{
	if (!EnsureVaultInReach())
	{
		return;
	}
	ADAPlayerState* PS = GetDAPlayerState();
	if (UDABankComponent* Bank = PS ? PS->GetBankComponent() : nullptr)
	{
		Bank->RequestDepositCoins(10);
		Redraw();
	}
}

void UDAUIBankPanel::HandleWithdrawCoinsClicked()
{
	if (!EnsureVaultInReach())
	{
		return;
	}
	ADAPlayerState* PS = GetDAPlayerState();
	if (UDABankComponent* Bank = PS ? PS->GetBankComponent() : nullptr)
	{
		Bank->RequestWithdrawCoins(10);
		Redraw();
	}
}

void UDAUIBankPanel::Redraw()
{
	if (!BagList || !VaultList || !WidgetTree)
	{
		return;
	}
	DAUIBuild::Clear(BagList);
	DAUIBuild::Clear(VaultList);
	BagItems.Reset();
	VaultItems.Reset();

	const ADAPlayerState* PS = GetDAPlayerState();
	const UDAInventoryComponent* Inv = PS ? PS->GetInventoryComponent() : nullptr;
	const UDABankComponent* Bank = PS ? PS->GetBankComponent() : nullptr;
	const UDAWalletComponent* Wallet = PS ? PS->GetWalletComponent() : nullptr;

	if (CoinSummaryText)
	{
		const int64 Purse = Wallet ? Wallet->GetCoins() : 0;
		const int64 Stored = Bank ? Bank->GetStoredCoins() : 0;
		CoinSummaryText->SetText(FText::Format(LOCTEXT("CoinFmt", "Purse: {0}  |  Town Vault: {1}"),
			FText::AsNumber(Purse), FText::AsNumber(Stored)));
	}

	if (Inv)
	{
		for (const FDAInventorySlot& SlotData : Inv->GetSlots())
		{
			if (!SlotData.IsEmpty())
			{
				const int32 Idx = BagItems.Add(SlotData.ItemId);
				UTextBlock* Label = nullptr;
				UDAUISlotButton* Btn = DAUIBuild::SlotButton(*WidgetTree, 0, Idx, Label, 340.f, 36.f);
				Label->SetText(FText::Format(LOCTEXT("SlotRow", "{0} x{1}"), FText::FromName(SlotData.ItemId), FText::AsNumber(SlotData.Count)));
				if (SlotData.HasProvenance())
				{
					Btn->SetToolTipText(DAUILoopText::MakersMark(SlotData.Provenance));
				}
				Btn->OnSlotClicked.AddDynamic(this, &UDAUIBankPanel::HandleBagSlotClicked);
				BagList->AddChildToVerticalBox(Btn)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
			}
		}
	}

	if (Bank)
	{
		for (const FDAInventorySlot& SlotData : Bank->GetVaultInventory().Slots)
		{
			if (!SlotData.IsEmpty())
			{
				const int32 Idx = VaultItems.Add(SlotData.ItemId);
				UTextBlock* Label = nullptr;
				UDAUISlotButton* Btn = DAUIBuild::SlotButton(*WidgetTree, 1, Idx, Label, 340.f, 36.f);
				Label->SetText(FText::Format(LOCTEXT("SlotRow", "{0} x{1}"), FText::FromName(SlotData.ItemId), FText::AsNumber(SlotData.Count)));
				if (SlotData.HasProvenance())
				{
					Btn->SetToolTipText(DAUILoopText::MakersMark(SlotData.Provenance));
				}
				Btn->OnSlotClicked.AddDynamic(this, &UDAUIBankPanel::HandleVaultSlotClicked);
				VaultList->AddChildToVerticalBox(Btn)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
