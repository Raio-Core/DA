// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAUIWidgets.h"
#include "DAUIBankPanel.generated.h"

class UButton;
class UDABankComponent;
class UTextBlock;
class UVerticalBox;

/**
 * Town Bank Storage screen inside UDAUIRoot. Shows Player Bag vs Bank Vault items and stored coin,
 * routing Deposit / Withdraw requests through UDABankComponent (validated by ADABankVault reach on the server).
 */
UCLASS()
class DAUI_API UDAUIBankPanel : public UDAUIPanel
{
	GENERATED_BODY()

public:
	virtual FText GetTabTitle() const override;
	virtual void OnPanelShown() override;

protected:
	virtual UWidget* BuildLayout(UWidgetTree& Tree) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	bool EnsureVaultInReach() const;
	void BindBankUpdates();
	void UnbindBankUpdates();
	UFUNCTION() void HandleBagSlotClicked(UDAUISlotButton* Button);
	UFUNCTION() void HandleVaultSlotClicked(UDAUISlotButton* Button);
	UFUNCTION() void HandleDepositCoinsClicked();
	UFUNCTION() void HandleWithdrawCoinsClicked();

	void Redraw();

	UPROPERTY(Transient) TObjectPtr<UTextBlock> CoinSummaryText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> BagList;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> VaultList;
	UPROPERTY(Transient) TObjectPtr<UButton> DepositCoinButton;
	UPROPERTY(Transient) TObjectPtr<UButton> WithdrawCoinButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;

	TArray<FName> BagItems;
	TArray<FName> VaultItems;
	TWeakObjectPtr<UDABankComponent> BoundBank;
	FDelegateHandle BankChangedHandle;
};
