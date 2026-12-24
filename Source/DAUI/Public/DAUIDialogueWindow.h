// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DADialogue.h"
#include "DAQuestTypes.h"
#include "Hire/DAHireRules.h"
#include "Shops/DAShopTypes.h"
#include "DAUIDialogueWindow.generated.h"

class UButton;
class UDAHireComponent;
class UDAQuestComponent;
class UDAShopComponent;
class UDAUISlotButton;
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;
class UWidget;

DECLARE_DELEGATE(FDAUIDialogueClosed);

/**
 * The talk window at the bottom of the screen. Shows what an NPC says (lines appear one after another, coloured by
 * topic), lets the player take any work they offer, hand in finished work for them, and ask what they would charge to
 * labour or stand guard, and, with a shopkeeper, buy and sell one at a time at the prices the server sent. Everything goes through the quest and hire components' ID-only requests; the server sets
 * every price and decides every answer. Created and shown by UDAUISubsystem when a dialogue arrives.
 */
UCLASS()
class DAUI_API UDAUIDialogueWindow : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Replaces whatever is showing with Dialogue and starts revealing its lines. */
	void ShowDialogue(const FDADialogueResult& Dialogue);

	FDANpcId GetNpc() const { return Current.Npc; }

	/** Called when the player presses Farewell. The subsystem hides the window and gives input back to the game. */
	FDAUIDialogueClosed OnCloseRequested;

	/** Stops listening for answers; call when the window is hidden. */
	void NotifyHidden();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	enum EGroup : int32 { GroupAccept = 1, GroupTurnIn = 2, GroupHireTask = 3, GroupDays = 4, GroupShopBuy = 5, GroupShopSell = 6, GroupHaggle = 7, GroupShopBuyCopy = 8, GroupShopSellCopy = 9 };

	UFUNCTION() void HandleSlotClicked(UDAUISlotButton* Button);
	UFUNCTION() void HandleFarewell();
	UFUNCTION() void HandleConfirmHire();
	UFUNCTION() void HandleQuestResult(int64 QuestId, EDAQuestResult Result);
	UFUNCTION() void HandleQuestsChanged();
	UFUNCTION() void HandleQuote(FDANpcId Npc, int64 DailyWage, EDAHireResult Result);
	UFUNCTION() void HandleHireResult(int64 ContractId, EDAHireResult Result);
	UFUNCTION() void HandleShopView(const FDAShopView& Shop);
	UFUNCTION() void HandleShopResult(FDANpcId Npc, FName ItemId, EDAShopResult Result, int64 Total);

	void Bind();
	void Unbind();
	void RebuildLines();
	void RebuildTurnIns();
	void RefreshQuote();
	void RebuildShop();
	FText ShopItemName(FName ItemId) const;
	UDAQuestComponent* FindQuests() const;
	UDAHireComponent* FindHire() const;
	UDAShopComponent* FindShop() const;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> LinesBox;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> TurnInBox;
	/** Trade lines when talking to a shopkeeper; empty and collapsed otherwise. */
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> ShopBox;
	UPROPERTY(Transient) TObjectPtr<UWidget> QuoteRow;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> QuoteText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DaysText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TotalText;
	UPROPERTY(Transient) TObjectPtr<UButton> HireButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FeedbackText;
	UPROPERTY(Transient) TObjectPtr<UButton> FarewellButton;

	/** One per line, revealed in order. */
	UPROPERTY(Transient) TArray<TObjectPtr<UWidget>> LineWidgets;
	/** Accept button per line (null for lines that offer nothing). */
	UPROPERTY(Transient) TArray<TObjectPtr<UDAUISlotButton>> AcceptButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> AcceptLabels;

	FDADialogueResult Current;
	TArray<int64> LineQuestIds;
	/** Quest IDs shown in the turn-in list, by button index. */
	TArray<int64> TurnInIds;
	/** Quests this window asked to accept and has not heard back about. */
	TSet<int64> PendingAccepts;
	TSet<int64> TakenHere;

	TWeakObjectPtr<UDAQuestComponent> BoundQuests;
	TWeakObjectPtr<UDAHireComponent> BoundHire;
	TWeakObjectPtr<UDAShopComponent> BoundShop;

	/** The shop of the NPC in this window, as the server last sent it. */
	FDAShopView ShopView;
	bool bHaveShop = false;

	/** One marked copy in the trade list, at the price drawn beside it. */
	struct FCopyOffer
	{
		FName ItemId;
		FGuid Copy;
		int64 Price = 0;
	};

	/** What the buttons on the marked copies' rows stand for, by button index. */
	TArray<FCopyOffer> CopyOffers;
	/** Asked for a better price and not heard back yet. */
	bool bHaggling = false;

	EDAHireTask QuoteTask = EDAHireTask::Labour;
	int64 QuotedWage = 0;
	bool bHaveQuote = false;
	int32 HireDays = 3;

	int32 RevealedLines = 0;
	float RevealTimer = 0.f;
	float FadeIn = 0.f;
};
