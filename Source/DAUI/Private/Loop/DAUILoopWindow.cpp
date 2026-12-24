// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loop/DAUILoopWindow.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Crafting/DACraftingStation.h"
#include "Crafting/DAQualityEffects.h"
#include "DAPlayerState.h"
#include "DAUIFormat.h"
#include "DAUISettings.h"
#include "DAUIWidgets.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Items/DAEquipmentComponent.h"
#include "Interaction/DAServerInteraction.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DARepair.h"
#include "Loop/DAUICraftingPanel.h"
#include "Loop/DAUILoopLogic.h"
#include "Loop/DAUILoopText.h"
#include "Loot/DALootContainer.h"
#include "Loot/DALooterComponent.h"
#include "Merchant/DAShopperComponent.h"
#include "Skills/DASkillComponent.h"

#define LOCTEXT_NAMESPACE "DAUILoopWindow"

namespace DAUILoopWindowPrivate
{
	enum EAction : int32
	{
		Buy1 = 2,
		Buy5 = 3,
		Sell1 = 4,
		SellAll = 5,
		Take = 6,
		TakeAll = 7,
		Repair = 8,
		BuyCopy = 9,
		SellCopy = 10,
		Inspect = 11,
	};

	int32 CountKey(int32 RowIndex, int32 Action) { return RowIndex * 16 + Action; }

	FString InventorySignature(const ADAPlayerState* PS)
	{
		FString Out;
		const UDAInventoryComponent* Inventory = PS ? PS->GetInventoryComponent() : nullptr;
		if (!Inventory)
		{
			return Out;
		}
		for (const FDAInventorySlot& InvSlot : Inventory->GetInventory().Slots)
		{
			Out += FString::Printf(TEXT("%s:%d:%d:%u;"), *InvSlot.ItemId.ToString(), InvSlot.Count, InvSlot.Wear, GetTypeHash(InvSlot.Provenance.InstanceId));
		}
		Out += Inventory->IsCrafting() ? TEXT("C") : TEXT("-");
		if (const UDAWalletComponent* Wallet = PS->GetWalletComponent())
		{
			Out += FString::Printf(TEXT("$%lld"), Wallet->GetCoins());
		}
		return Out;
	}

	/** What the repair rows depend on besides the bag. */
	FString RepairSignature(const ADAPlayerState* PS)
	{
		FString Out;
		if (const UDAEquipmentComponent* Gear = PS ? PS->GetEquipmentComponent() : nullptr)
		{
			for (int32 SlotIndex = 0; SlotIndex < Gear->NumSlots(); ++SlotIndex)
			{
				if (const int32 Wear = Gear->GetEquipment().GetWear(SlotIndex); Wear > 0)
				{
					Out += FString::Printf(TEXT("|w%d:%s:%d"), SlotIndex, *Gear->GetEquippedItem(SlotIndex).ToString(), Wear);
				}
			}
			Out += Gear->IsRepairing() ? TEXT("R") : TEXT("-");
		}
		if (const UDASkillComponent* Skills = UDASkillComponent::FindFor(PS))
		{
			Out += FString::Printf(TEXT("s%d"), Skills->GetSkillLevel(FDARepairTuning::Get().RepairSkill));
		}
		return Out;
	}

	double ServerNow(const UWorld* World)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	}
}

TSharedRef<SWidget> UDAUILoopWindow::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UWidgetTree& Tree = *WidgetTree;
		UCanvasPanel* Canvas = Tree.ConstructWidget<UCanvasPanel>();

		UBorder* Frame = Tree.ConstructWidget<UBorder>();
		DAUIBuild::StyleWindow(Frame);
		Frame->SetPadding(FMargin(16.f));
		WindowSlot = Canvas->AddChildToCanvas(Frame);
		WindowSlot->SetAutoSize(true);

		WindowSize = Tree.ConstructWidget<USizeBox>();
		Frame->SetContent(WindowSize);

		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
		WindowSize->AddChild(Column);

		UHorizontalBox* Header = Tree.ConstructWidget<UHorizontalBox>();
		TitleText = DAUIBuild::Text(Tree, FText::GetEmpty(), 20, DAUIBuild::AccentColor());
		Header->AddChildToHorizontalBox(TitleText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CloseButton = DAUIBuild::TextButton(Tree, LOCTEXT("Close", "Close (Esc)"));
		Header->AddChildToHorizontalBox(CloseButton);
		Column->AddChildToVerticalBox(Header);

		InfoText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14, DAUIBuild::DimTextColor());
		InfoText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(InfoText)->SetPadding(FMargin(0.f, 4.f, 0.f, 8.f));

		RowScroll = Tree.ConstructWidget<UScrollBox>();
		RowList = Tree.ConstructWidget<UVerticalBox>();
		RowScroll->AddChild(RowList);
		Column->AddChildToVerticalBox(RowScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		CraftingPanel = Tree.ConstructWidget<UDAUICraftingPanel>();
		Column->AddChildToVerticalBox(CraftingPanel)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
		FeedbackText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(FeedbackText)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

		CloseButton->OnClicked.AddUniqueDynamic(this, &UDAUILoopWindow::HandleCloseClicked);
		WidgetTree->RootWidget = Canvas;
		ApplyLayout();
	}
	return Super::RebuildWidget();
}

void UDAUILoopWindow::ApplyLayout()
{
	if (!WindowSlot || !WindowSize || !RowScroll || !CraftingPanel)
	{
		return;
	}
	const bool bCrafting = Mode == EDAUILoopMode::Crafting;
	// With the crafting screen the rows are the repairs: a smaller share above it, there only when something needs mending.
	RowScroll->SetVisibility(bCrafting ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	if (UVerticalBoxSlot* RowSlot = Cast<UVerticalBoxSlot>(RowScroll->Slot))
	{
		FSlateChildSize RowShare(ESlateSizeRule::Fill);
		RowShare.Value = bCrafting ? 0.35f : 1.f;
		RowSlot->SetSize(RowShare);
	}
	CraftingPanel->SetVisibility(bCrafting ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (bCrafting)
	{
		const FVector2D CraftingSize = GetDefault<UDAUISettings>()->CraftingWindowSize;
		WindowSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		WindowSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		WindowSize->SetWidthOverride(static_cast<float>(CraftingSize.X));
		WindowSize->SetHeightOverride(static_cast<float>(CraftingSize.Y));
	}
	else
	{
		// Right of centre, so the character stays visible on the left.
		WindowSlot->SetAnchors(FAnchors(0.62f, 0.5f, 0.62f, 0.5f));
		WindowSlot->SetAlignment(FVector2D(0.f, 0.5f));
		WindowSize->SetWidthOverride(620.f);
		WindowSize->SetHeightOverride(560.f);
	}
}

void UDAUILoopWindow::ShowFor(EDAUILoopMode InMode, AActor* InTarget)
{
	Mode = InMode;
	Target = InTarget;
	LastSignature.Reset();
	bDirty = true;
	SetFeedback(FText::GetEmpty(), false);
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	ApplyLayout();
	if (Mode == EDAUILoopMode::Crafting && CraftingPanel)
	{
		CraftingPanel->ShowStation(Cast<ADACraftingStation>(InTarget));
	}
	Redraw();
}

void UDAUILoopWindow::Hide()
{
	Mode = EDAUILoopMode::None;
	Target = nullptr;
	SetVisibility(ESlateVisibility::Collapsed);
}

void UDAUILoopWindow::SetFeedback(const FText& Text, bool bBad)
{
	if (FeedbackText)
	{
		FeedbackText->SetText(Text);
		FeedbackText->SetColorAndOpacity(FSlateColor(bBad ? DAUIBuild::BadColor() : DAUIBuild::AccentColor()));
	}
}

void UDAUILoopWindow::HandleCloseClicked()
{
	// The subsystem notices the hidden window and gives the mouse back to the game.
	Hide();
}

void UDAUILoopWindow::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Mode == EDAUILoopMode::None)
	{
		return;
	}
	SecondsSinceCheck += InDeltaTime;
	if (!bDirty && SecondsSinceCheck < 0.25f)
	{
		return;
	}
	SecondsSinceCheck = 0.f;
	const FString Signature = BuildSignature();
	if (bDirty || Signature != LastSignature)
	{
		Redraw();
	}
}

FString UDAUILoopWindow::BuildSignature() const
{
	using namespace DAUILoopWindowPrivate;
	const ADAPlayerState* PS = GetOwningPlayerState<ADAPlayerState>();
	FString Out = InventorySignature(PS);
	AActor* Actor = Target.Get();
	if (Mode == EDAUILoopMode::Crafting)
	{
		Out += RepairSignature(PS);
		// A new level can open a recipe, and it may arrive after the bag does.
		if (const UDASkillComponent* Skills = PS ? PS->GetSkillComponent() : nullptr)
		{
			for (const FDASkillProgress& Progress : Skills->GetAllProgress())
			{
				Out += FString::Printf(TEXT("|k%s:%d"), *Progress.SkillId.ToString(), Progress.Level);
			}
		}
	}
	else if (Mode == EDAUILoopMode::Merchant)
	{
		if (const IDAMerchantTrader* Trader = Cast<IDAMerchantTrader>(Actor))
		{
			Out += FString::Printf(TEXT("|m%lld"), Trader->GetTraderCoins());
			for (const FDAMerchantLine& Line : Trader->GetTraderLines())
			{
				Out += FString::Printf(TEXT(",%d"), Line.Stock);
				for (const FDAItemProvenance& Mark : Line.Marks)
				{
					Out += FString::Printf(TEXT("m%u"), GetTypeHash(Mark.InstanceId));
				}
			}
		}
	}
	else if (Mode == EDAUILoopMode::Loot)
	{
		if (const ADALootContainer* Container = Cast<ADALootContainer>(Actor))
		{
			for (const FDAInventorySlot& InvSlot : Container->GetSlots())
			{
				Out += FString::Printf(TEXT("|%s:%d"), *InvSlot.ItemId.ToString(), InvSlot.Count);
			}
			Out += FString::Printf(TEXT("|t%d"), DAUILoopLogic::ClaimSecondsLeft(Container->GetExclusiveUntilServerTime(), ServerNow(GetWorld())));
		}
	}
	return Out;
}

void UDAUILoopWindow::Redraw()
{
	bDirty = false;
	LastSignature = BuildSignature();
	if (!RowList)
	{
		return;
	}
	DAUIBuild::Clear(RowList);
	RowCounts.Reset();
	CopyOffers.Reset();
	switch (Mode)
	{
	case EDAUILoopMode::Crafting: DrawCrafting(); break;
	case EDAUILoopMode::Merchant: DrawMerchant(); break;
	case EDAUILoopMode::Loot: DrawLoot(); break;
	default: break;
	}
}

void UDAUILoopWindow::AddRow(const FText& Label, const TArray<TPair<int32, FText>>& Buttons, const TArray<bool>& Enabled, int32 RowIndex, bool bDim, FName IconItem)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	if (!IconItem.IsNone())
	{
		UImage* Icon = WidgetTree->ConstructWidget<UImage>();
		DAUIBuild::SetItemIcon(Icon, this, IconItem, GetDefault<UDAUISettings>()->TradeRowIconSize);
		UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(Icon);
		IconSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		IconSlot->SetVerticalAlignment(VAlign_Center);
	}
	UTextBlock* Text = DAUIBuild::Text(*WidgetTree, Label, 14, bDim ? DAUIBuild::DimTextColor() : FLinearColor::White);
	Text->SetAutoWrapText(true);
	UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(Text);
	TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TextSlot->SetVerticalAlignment(VAlign_Center);
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		UTextBlock* ButtonLabel = nullptr;
		UDAUISlotButton* Button = DAUIBuild::SlotButton(*WidgetTree, Buttons[Index].Key, RowIndex, ButtonLabel, 72.f, 32.f);
		ButtonLabel->SetText(Buttons[Index].Value);
		Button->SetIsEnabled(Enabled.IsValidIndex(Index) ? Enabled[Index] : true);
		Button->OnSlotClicked.AddUniqueDynamic(this, &UDAUILoopWindow::HandleRowButton);
		Row->AddChildToHorizontalBox(Button)->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
	}
	RowList->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 3.f));
}

void UDAUILoopWindow::DrawCrafting()
{
	const ADACraftingStation* Station = Cast<ADACraftingStation>(Target.Get());
	if (!Station)
	{
		return;
	}
	TitleText->SetText(Station->GetStationName());
	const FDACraftingStationInfo* Info = FDACraftingRules::FindStationInfo(Station->GetStationTag());
	InfoText->SetText(Info ? Info->Description : FText::GetEmpty());
	DrawRepairs();
	RowScroll->SetVisibility(RowList->HasAnyChildren() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	CraftingPanel->Redraw();
}

void UDAUILoopWindow::DrawRepairs()
{
	using namespace DAUILoopWindowPrivate;
	const ADACraftingStation* Station = Cast<ADACraftingStation>(Target.Get());
	const ADAPlayerState* PS = GetOwningPlayerState<ADAPlayerState>();
	const UDAEquipmentComponent* Gear = PS ? PS->GetEquipmentComponent() : nullptr;
	const UDAInventoryComponent* Inventory = PS ? PS->GetInventoryComponent() : nullptr;
	const FDARepairTuning& Tuning = FDARepairTuning::Get();
	if (!Station || !Gear || !Inventory || !Tuning.bEnabled || !FDACraftingRules::StationServes(Station->GetStationTag(), Tuning.Station))
	{
		return;
	}

	bool bAny = false;
	for (int32 SlotIndex = 0; SlotIndex < Gear->NumSlots(); ++SlotIndex)
	{
		FDARepairQuote Quote;
		const EDARepairResult Check = Gear->CheckRepair(SlotIndex, Quote);
		if (Check == EDARepairResult::NothingToRepair)
		{
			continue;
		}
		if (!bAny)
		{
			bAny = true;
			AddRow(LOCTEXT("Repairs", "Mend what you are wearing:"), {}, {}, INDEX_NONE, true);
		}

		FString Needs;
		for (const FDAItemAmount& Material : Quote.Materials)
		{
			Needs += FString::Printf(TEXT("%s%s %d/%d"), Needs.IsEmpty() ? TEXT("") : TEXT(", "), *DAUILoopText::ItemName(this, Material.GetItemId()).ToString(),
				Inventory->CountItem(Material.GetItemId()), Material.Count);
		}
		// The counts already say what is missing and the greyed button that work is under way; other reasons need words.
		if (Check != EDARepairResult::Success && Check != EDARepairResult::MissingMaterials && Check != EDARepairResult::Busy)
		{
			Needs += FString::Printf(TEXT("%s%s"), Needs.IsEmpty() ? TEXT("") : TEXT("  -  "), *DAUIFormat::RepairResult(Check).ToString());
		}
		const FText Label = FText::Format(LOCTEXT("RepairRow", "{0} {1}/{2} ({3}s)\n{4}"), DAUILoopText::ItemName(this, Gear->GetEquippedItem(SlotIndex)),
			FText::AsNumber(Gear->GetSlotDurability(SlotIndex)), FText::AsNumber(Gear->GetSlotMaxDurability(SlotIndex)),
			FText::AsNumber(FMath::CeilToInt32(Quote.Seconds)), FText::FromString(Needs));
		AddRow(Label, {TPair<int32, FText>(Repair, LOCTEXT("Repair", "Repair"))}, {Check == EDARepairResult::Success}, SlotIndex,
			Check != EDARepairResult::Success && Check != EDARepairResult::Busy);
	}
}

void UDAUILoopWindow::DrawMerchant()
{
	using namespace DAUILoopWindowPrivate;
	const IDAMerchantTrader* Trader = Cast<IDAMerchantTrader>(Target.Get());
	const ADAPlayerState* PS = GetOwningPlayerState<ADAPlayerState>();
	const UDAInventoryComponent* Inventory = PS ? PS->GetInventoryComponent() : nullptr;
	const UDAWalletComponent* Wallet = PS ? PS->GetWalletComponent() : nullptr;
	if (!Trader || !Inventory || !Wallet)
	{
		return;
	}
	TitleText->SetText(Trader->GetTraderName());
	const int64 PlayerCoins = Wallet->GetCoins();
	const int64 MerchantCoins = Trader->GetTraderCoins();
	InfoText->SetText(FText::Format(LOCTEXT("MerchantInfo", "Your coin: {0}.  Their purse: {1}.  They buy cheaper than they sell; crafted goods pay better than raw ones, and well made ones better still."),
		DAUIFormat::Coins(PlayerCoins), DAUIFormat::Coins(MerchantCoins)));

	const TArray<FDAMerchantLine> Lines = Trader->GetTraderLines();
	if (Lines.IsEmpty())
	{
		AddRow(LOCTEXT("Closed", "This merchant is closed."), {}, {}, INDEX_NONE, true);
		return;
	}
	for (int32 LineIndex = 0; LineIndex < Lines.Num(); ++LineIndex)
	{
		const FDAMerchantLine& Line = Lines[LineIndex];
		const FDAUIMerchantRow Row = DAUILoopLogic::MakeMerchantRow(LineIndex, Line, Inventory->GetInventory().CountPlainItem(Line.ItemId), PlayerCoins, MerchantCoins,
			Trader->GetTraderMaxUnitsPerTrade());

		FString Prices;
		if (Row.SellPrice > 0)
		{
			Prices += FString::Printf(TEXT("sells %s"), *DAUIFormat::Coins(Row.SellPrice).ToString());
		}
		if (Row.BuyPrice > 0)
		{
			Prices += FString::Printf(TEXT("%sbuys %s"), Prices.IsEmpty() ? TEXT("") : TEXT(" | "), *DAUIFormat::Coins(Row.BuyPrice).ToString());
		}
		const FText Label = FText::Format(LOCTEXT("MerchantRow", "{0}   ({1})\nyou have {2}, they have {3}"),
			DAUILoopText::ItemName(this, Row.ItemId), FText::FromString(Prices), FText::AsNumber(Row.PlayerHas), FText::AsNumber(Row.Stock));

		TArray<TPair<int32, FText>> Buttons;
		TArray<bool> Enabled;
		if (Row.SellPrice > 0)
		{
			Buttons.Emplace(Buy1, LOCTEXT("Buy1", "Buy 1"));
			Enabled.Add(Row.MaxPlayerBuy >= 1);
			RowCounts.Add(CountKey(LineIndex, Buy1), 1);
			Buttons.Emplace(Buy5, LOCTEXT("Buy5", "Buy 5"));
			Enabled.Add(Row.MaxPlayerBuy >= 5);
			RowCounts.Add(CountKey(LineIndex, Buy5), 5);
		}
		if (Row.BuyPrice > 0)
		{
			Buttons.Emplace(Sell1, LOCTEXT("Sell1", "Sell 1"));
			Enabled.Add(Row.MaxPlayerSell >= 1);
			RowCounts.Add(CountKey(LineIndex, Sell1), 1);
			Buttons.Emplace(SellAll, FText::Format(LOCTEXT("SellAll", "Sell {0}"), FText::AsNumber(FMath::Max(1, Row.MaxPlayerSell))));
			Enabled.Add(Row.MaxPlayerSell >= 2);
			RowCounts.Add(CountKey(LineIndex, SellAll), FMath::Max(1, Row.MaxPlayerSell));
		}
		AddRow(Label, Buttons, Enabled, LineIndex, Row.PlayerHas == 0 && Row.MaxPlayerBuy == 0, Row.ItemId);

		// Crafted copies, each with its mark and a price for its quality.
		const FDAQualityEffects& Quality = FDAQualityEffects::Get();
		auto AddCopyRow = [this, LineIndex, &Row](const FDAItemProvenance& Mark, int32 Action, int64 Price, bool bEnabled)
		{
			FCopyOffer& Offer = CopyOffers.AddDefaulted_GetRef();
			Offer.LineIndex = LineIndex;
			Offer.Copy = Mark.InstanceId;
			Offer.Price = Price;
			const FText Terms = FText::Format(Action == BuyCopy ? LOCTEXT("CopySells", "sells {0}") : LOCTEXT("CopyBuys", "yours, buys {0}"), DAUIFormat::Coins(Price));
			AddRow(FText::Format(LOCTEXT("CopyRow", "{0}   ({1})\n{2}"), DAUILoopText::ItemName(this, Row.ItemId), Terms, DAUILoopText::MakersMark(Mark)),
				{TPair<int32, FText>(Action, Action == BuyCopy ? LOCTEXT("BuyCopy", "Buy") : LOCTEXT("SellCopy", "Sell"))}, {bEnabled}, CopyOffers.Num() - 1, false, Row.ItemId);
		};
		if (Line.SellPrice > 0)
		{
			for (const FDAItemProvenance& Mark : Line.Marks)
			{
				const int64 Price = Quality.PriceToAsk(Line.SellPrice, Mark);
				AddCopyRow(FDAItemProvenanceRules::SoldOnByTrader(Mark), BuyCopy, Price, PlayerCoins >= Price);
			}
		}
		if (Line.BuyPrice > 0)
		{
			for (const FDAInventorySlot& Held : Inventory->GetInventory().Slots)
			{
				if (!Held.IsEmpty() && Held.ItemId == Line.ItemId && Held.HasProvenance() && Held.Wear <= 0)
				{
					const int64 Price = Quality.PriceToPay(Line.BuyPrice, Held.Provenance);
					AddCopyRow(Held.Provenance, SellCopy, Price, MerchantCoins >= Price && Line.Stock < Line.MaxStock);
				}
			}
		}
	}
}

void UDAUILoopWindow::DrawLoot()
{
	using namespace DAUILoopWindowPrivate;
	const ADALootContainer* Container = Cast<ADALootContainer>(Target.Get());
	if (!Container)
	{
		return;
	}
	TitleText->SetText(LOCTEXT("LootTitle", "Remains"));
	const int32 ClaimLeft = DAUILoopLogic::ClaimSecondsLeft(Container->GetExclusiveUntilServerTime(), ServerNow(GetWorld()));
	InfoText->SetText(ClaimLeft > 0
		? FText::Format(LOCTEXT("Claim", "For {0} more seconds only the fallen and their killer may take from these. Then anyone may."), FText::AsNumber(ClaimLeft))
		: LOCTEXT("Open", "Anyone may take from these remains. They crumble before long, with whatever is left."));

	const TArray<FDAInventorySlot> Slots = Container->GetSlots();
	bool bAny = false;
	for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
	{
		const FDAInventorySlot& InvSlot = Slots[SlotIndex];
		if (InvSlot.IsEmpty())
		{
			continue;
		}
		bAny = true;
		const FText Name = DAUILoopText::ItemName(this, InvSlot.ItemId);
		const FText Label = InvSlot.HasProvenance()
			? FText::Format(LOCTEXT("LootRowMarked", "{0}\n{1}"), Name, DAUILoopText::MakersMark(InvSlot.Provenance))
			: FText::Format(LOCTEXT("LootRow", "{0} x{1}"), Name, FText::AsNumber(InvSlot.Count));
		AddRow(Label,
			{TPair<int32, FText>(Take, LOCTEXT("Take", "Take"))}, {true}, SlotIndex, false, InvSlot.ItemId);
	}
	if (bAny)
	{
		AddRow(FText::GetEmpty(), {TPair<int32, FText>(TakeAll, LOCTEXT("TakeAll", "Take all"))}, {true}, INDEX_NONE);
	}
	else
	{
		AddRow(LOCTEXT("Empty", "Nothing is left."), {}, {}, INDEX_NONE, true);
	}
	// Read how they died; the answer comes back as a notice and a chat line.
	AddRow(LOCTEXT("InspectRow", "Look closer at the body."), {TPair<int32, FText>(Inspect, LOCTEXT("Inspect", "Inspect"))}, {true}, INDEX_NONE);
}

void UDAUILoopWindow::HandleRowButton(UDAUISlotButton* Button)
{
	using namespace DAUILoopWindowPrivate;
	ADAPlayerState* PS = GetOwningPlayerState<ADAPlayerState>();
	AActor* Actor = Target.Get();
	if (!Button || !PS || !Actor)
	{
		return;
	}
	SetFeedback(FText::GetEmpty(), false);
	switch (Button->Group)
	{
	case Repair:
		if (UDAEquipmentComponent* Gear = PS->GetEquipmentComponent())
		{
			Gear->RequestRepairSlot(Button->Index);
		}
		break;
	case Buy1:
	case Buy5:
	case Sell1:
	case SellAll:
	{
		const IDAMerchantTrader* Trader = Cast<IDAMerchantTrader>(Actor);
		UDAShopperComponent* Shopper = PS->GetShopperComponent();
		const TArray<FDAMerchantLine> Lines = Trader ? Trader->GetTraderLines() : TArray<FDAMerchantLine>();
		const int32* Count = RowCounts.Find(CountKey(Button->Index, Button->Group));
		if (!Shopper || !Count || !Lines.IsValidIndex(Button->Index))
		{
			break;
		}
		const FDAMerchantLine& Line = Lines[Button->Index];
		if (Button->Group == Buy1 || Button->Group == Buy5)
		{
			Shopper->RequestBuy(Actor, Button->Index, *Count, Line.SellPrice, FGuid());
		}
		else
		{
			Shopper->RequestSell(Actor, Button->Index, *Count, Line.BuyPrice, FGuid());
		}
		break;
	}
	case BuyCopy:
	case SellCopy:
		if (UDAShopperComponent* Shopper = PS->GetShopperComponent(); Shopper && CopyOffers.IsValidIndex(Button->Index))
		{
			const FCopyOffer& Offer = CopyOffers[Button->Index];
			if (Button->Group == BuyCopy)
			{
				Shopper->RequestBuy(Actor, Offer.LineIndex, 1, Offer.Price, Offer.Copy);
			}
			else
			{
				Shopper->RequestSell(Actor, Offer.LineIndex, 1, Offer.Price, Offer.Copy);
			}
		}
		break;
	case Take:
	case TakeAll:
		if (UDALooterComponent* Looter = PS->GetLooterComponent())
		{
			ADALootContainer* Container = Cast<ADALootContainer>(Actor);
			if (Button->Group == Take)
			{
				Looter->RequestTakeSlot(Container, Button->Index);
			}
			else
			{
				Looter->RequestTakeAll(Container);
			}
		}
		break;
	case Inspect:
		if (UDAInteractionComponent* Interaction = PS->GetInteractionComponent())
		{
			Interaction->RequestInteract(Actor);
		}
		break;
	default:
		break;
	}
	bDirty = true;
}

#undef LOCTEXT_NAMESPACE
