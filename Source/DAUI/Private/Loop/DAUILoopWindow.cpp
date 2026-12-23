// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loop/DAUILoopWindow.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Crafting/DACraftingStation.h"
#include "DAPlayerState.h"
#include "DAUIFormat.h"
#include "DAUIWidgets.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DARecipeDefinition.h"
#include "Items/DARepair.h"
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
		Craft = 1,
		Buy1 = 2,
		Buy5 = 3,
		Sell1 = 4,
		SellAll = 5,
		Take = 6,
		TakeAll = 7,
		Repair = 8,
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
			Out += FString::Printf(TEXT("%s:%d:%d;"), *InvSlot.ItemId.ToString(), InvSlot.Count, InvSlot.Wear);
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
		UCanvasPanelSlot* FrameSlot = Canvas->AddChildToCanvas(Frame);
		// Right of centre, so the character stays visible on the left.
		FrameSlot->SetAnchors(FAnchors(0.62f, 0.5f, 0.62f, 0.5f));
		FrameSlot->SetAlignment(FVector2D(0.f, 0.5f));
		FrameSlot->SetAutoSize(true);

		USizeBox* Size = Tree.ConstructWidget<USizeBox>();
		Size->SetWidthOverride(620.f);
		Size->SetHeightOverride(560.f);
		Frame->SetContent(Size);

		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
		Size->AddChild(Column);

		UHorizontalBox* Header = Tree.ConstructWidget<UHorizontalBox>();
		TitleText = DAUIBuild::Text(Tree, FText::GetEmpty(), 20, DAUIBuild::AccentColor());
		Header->AddChildToHorizontalBox(TitleText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CloseButton = DAUIBuild::TextButton(Tree, LOCTEXT("Close", "Close (Esc)"));
		Header->AddChildToHorizontalBox(CloseButton);
		Column->AddChildToVerticalBox(Header);

		InfoText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14, DAUIBuild::DimTextColor());
		InfoText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(InfoText)->SetPadding(FMargin(0.f, 4.f, 0.f, 8.f));

		UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
		RowList = Tree.ConstructWidget<UVerticalBox>();
		Scroll->AddChild(RowList);
		Column->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
		FeedbackText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(FeedbackText)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));

		CloseButton->OnClicked.AddUniqueDynamic(this, &UDAUILoopWindow::HandleCloseClicked);
		WidgetTree->RootWidget = Canvas;
	}
	return Super::RebuildWidget();
}

void UDAUILoopWindow::ShowFor(EDAUILoopMode InMode, AActor* InTarget)
{
	Mode = InMode;
	Target = InTarget;
	LastSignature.Reset();
	bDirty = true;
	SetFeedback(FText::GetEmpty(), false);
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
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
	}
	else if (Mode == EDAUILoopMode::Merchant)
	{
		if (const IDAMerchantTrader* Trader = Cast<IDAMerchantTrader>(Actor))
		{
			Out += FString::Printf(TEXT("|m%lld"), Trader->GetTraderCoins());
			for (const FDAMerchantLine& Line : Trader->GetTraderLines())
			{
				Out += FString::Printf(TEXT(",%d"), Line.Stock);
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
	RowRecipes.Reset();
	RowCounts.Reset();
	switch (Mode)
	{
	case EDAUILoopMode::Crafting: DrawCrafting(); break;
	case EDAUILoopMode::Merchant: DrawMerchant(); break;
	case EDAUILoopMode::Loot: DrawLoot(); break;
	default: break;
	}
}

void UDAUILoopWindow::AddRow(const FText& Label, const TArray<TPair<int32, FText>>& Buttons, const TArray<bool>& Enabled, int32 RowIndex, bool bDim)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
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
	using namespace DAUILoopWindowPrivate;
	const ADACraftingStation* Station = Cast<ADACraftingStation>(Target.Get());
	const ADAPlayerState* PS = GetOwningPlayerState<ADAPlayerState>();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	const UDAInventoryComponent* Inventory = PS ? PS->GetInventoryComponent() : nullptr;
	if (!Station || !Catalog || !Inventory)
	{
		return;
	}
	const UDAEquipmentComponent* Gear = PS->GetEquipmentComponent();
	const bool bBusy = Inventory->IsCrafting() || (Gear && Gear->IsRepairing());
	TitleText->SetText(Station->GetStationName());
	InfoText->SetText(bBusy
		? LOCTEXT("Busy", "You are working on something. Stay close to the station until it is done.")
		: LOCTEXT("CraftHint", "Stay at the station while you work; walking away spoils nothing but stops the work."));

	// This station's recipes first, then what can be made by hand anywhere.
	TArray<const UDARecipeDefinition*> StationRecipes;
	TArray<const UDARecipeDefinition*> HandRecipes;
	for (const FName RecipeId : Catalog->GetRecipeIds())
	{
		const UDARecipeDefinition* Recipe = Catalog->FindRecipeDefinition(RecipeId);
		if (!Recipe || !Recipe->IsWellFormed())
		{
			continue;
		}
		const FGameplayTag Required = FDACraftingRules::GetRequiredStation(*Recipe);
		if (!Required.IsValid())
		{
			HandRecipes.Add(Recipe);
		}
		else if (FDACraftingRules::StationServes(Station->GetStationTag(), Required))
		{
			StationRecipes.Add(Recipe);
		}
	}

	auto DrawRecipe = [&](const UDARecipeDefinition& Recipe)
	{
		const FDAUIRecipeRow Row = DAUILoopLogic::MakeRecipeRow(*Catalog, Recipe, Inventory->GetInventory());
		FString Needs;
		for (const FDAUIRecipePart& Part : Row.Inputs)
		{
			Needs += FString::Printf(TEXT("%s%s %d/%d"), Needs.IsEmpty() ? TEXT("") : TEXT(", "), *DAUILoopText::ItemName(this, Part.ItemId).ToString(), Part.Have, Part.Need);
		}
		FString Makes;
		for (const FDAUIRecipePart& Part : Row.Outputs)
		{
			Makes += FString::Printf(TEXT("%s%s x%d"), Makes.IsEmpty() ? TEXT("") : TEXT(", "), *DAUILoopText::ItemName(this, Part.ItemId).ToString(), Part.Need);
		}
		const FText Label = FText::Format(LOCTEXT("RecipeRow", "{0} ({1}s)\n{2}  ->  {3}"), DAUILoopText::RecipeName(this, Row.RecipeId),
			FText::AsNumber(FMath::RoundToInt(Row.Seconds)), FText::FromString(Needs), FText::FromString(Makes));
		const int32 RowIndex = RowRecipes.Add(Row.RecipeId);
		AddRow(Label, {TPair<int32, FText>(Craft, LOCTEXT("Craft", "Make"))}, {Row.bCanCraft && !bBusy}, RowIndex, !Row.bCanCraft);
	};

	DrawRepairs();

	if (StationRecipes.IsEmpty())
	{
		AddRow(LOCTEXT("NoStationRecipes", "Nothing is made at this station yet."), {}, {}, INDEX_NONE, true);
	}
	for (const UDARecipeDefinition* Recipe : StationRecipes)
	{
		DrawRecipe(*Recipe);
	}
	if (!HandRecipes.IsEmpty())
	{
		AddRow(LOCTEXT("ByHand", "By hand, anywhere:"), {}, {}, INDEX_NONE, true);
		for (const UDARecipeDefinition* Recipe : HandRecipes)
		{
			DrawRecipe(*Recipe);
		}
	}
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
	InfoText->SetText(FText::Format(LOCTEXT("MerchantInfo", "Your coin: {0}.  Their purse: {1}.  They buy cheaper than they sell; crafted goods pay better than raw ones."),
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
		const FDAUIMerchantRow Row = DAUILoopLogic::MakeMerchantRow(LineIndex, Line, Inventory->CountUnwornItem(Line.ItemId), PlayerCoins, MerchantCoins,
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
		AddRow(Label, Buttons, Enabled, LineIndex, Row.PlayerHas == 0 && Row.MaxPlayerBuy == 0);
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
		AddRow(FText::Format(LOCTEXT("LootRow", "{0} x{1}"), DAUILoopText::ItemName(this, InvSlot.ItemId), FText::AsNumber(InvSlot.Count)),
			{TPair<int32, FText>(Take, LOCTEXT("Take", "Take"))}, {true}, SlotIndex);
	}
	if (bAny)
	{
		AddRow(FText::GetEmpty(), {TPair<int32, FText>(TakeAll, LOCTEXT("TakeAll", "Take all"))}, {true}, INDEX_NONE);
	}
	else
	{
		AddRow(LOCTEXT("Empty", "Nothing is left."), {}, {}, INDEX_NONE, true);
	}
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
	case Craft:
		if (UDAInventoryComponent* Inventory = PS->GetInventoryComponent(); Inventory && RowRecipes.IsValidIndex(Button->Index))
		{
			Inventory->RequestCraft(FPrimaryAssetId(UDARecipeDefinition::RecipeAssetType, RowRecipes[Button->Index]));
		}
		break;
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
			Shopper->RequestBuy(Actor, Button->Index, *Count, Line.SellPrice);
		}
		else
		{
			Shopper->RequestSell(Actor, Button->Index, *Count, Line.BuyPrice);
		}
		break;
	}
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
	default:
		break;
	}
	bDirty = true;
}

#undef LOCTEXT_NAMESPACE
