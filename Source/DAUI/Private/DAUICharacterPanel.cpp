// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAUICharacterPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Crafting/DAQualityEffects.h"
#include "DAPlayerState.h"
#include "DAUICharacterLogic.h"
#include "DAUIFormat.h"
#include "Items/DADurability.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Loop/DAUILoopText.h"

#define LOCTEXT_NAMESPACE "DAUICharacterPanel"

namespace
{
	constexpr int32 BagColumns = 6;

	FText ItemName(const UObject* Context, FName ItemId)
	{
		if (const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(Context))
		{
			if (const UDAItemDefinition* Def = Catalog->FindItemDefinition(ItemId))
			{
				if (!Def->DisplayName.IsEmpty())
				{
					return Def->DisplayName;
				}
			}
		}
		return FText::FromName(ItemId);
	}
}

FText UDAUICharacterPanel::GetTabTitle() const
{
	return LOCTEXT("Title", "Character (I)");
}

UDAInventoryComponent* UDAUICharacterPanel::GetInventory() const
{
	const ADAPlayerState* PS = GetDAPlayerState();
	return PS ? PS->GetInventoryComponent() : nullptr;
}

UDAEquipmentComponent* UDAUICharacterPanel::GetEquipment() const
{
	const ADAPlayerState* PS = GetDAPlayerState();
	return PS ? PS->GetEquipmentComponent() : nullptr;
}

UWidget* UDAUICharacterPanel::BuildLayout(UWidgetTree& Tree)
{
	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();

	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
	Column->AddChildToVerticalBox(Row)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Worn gear.
	UVerticalBox* GearColumn = Tree.ConstructWidget<UVerticalBox>();
	GearColumn->AddChildToVerticalBox(DAUIBuild::Text(Tree, LOCTEXT("Gear", "Worn gear"), 16, DAUIBuild::AccentColor()));
	GearList = Tree.ConstructWidget<UVerticalBox>();
	GearColumn->AddChildToVerticalBox(GearList);
	Row->AddChildToHorizontalBox(GearColumn)->SetPadding(FMargin(0.f, 0.f, 24.f, 0.f));

	// Bags.
	UVerticalBox* BagColumn = Tree.ConstructWidget<UVerticalBox>();
	WeightText = DAUIBuild::Text(Tree, FText::GetEmpty(), 16, DAUIBuild::AccentColor());
	BagColumn->AddChildToVerticalBox(WeightText);
	UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
	BagGrid = Tree.ConstructWidget<UUniformGridPanel>();
	BagGrid->SetSlotPadding(FMargin(3.f));
	Scroll->AddChild(BagGrid);
	BagColumn->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	Row->AddChildToHorizontalBox(BagColumn)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Details and actions.
	DetailText = DAUIBuild::Text(Tree, LOCTEXT("Hint", "Click an item to select it."), 14, DAUIBuild::DimTextColor());
	DetailText->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(DetailText)->SetPadding(FMargin(0.f, 8.f));

	UHorizontalBox* Buttons = Tree.ConstructWidget<UHorizontalBox>();
	auto AddButton = [&](TObjectPtr<UButton>& Out, const FText& Label)
	{
		Out = DAUIBuild::TextButton(Tree, Label);
		Buttons->AddChildToHorizontalBox(Out)->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
	};
	AddButton(UseButton, LOCTEXT("Use", "Use"));
	AddButton(EquipButton, LOCTEXT("Equip", "Wear"));
	AddButton(TetherButton, LOCTEXT("Tether", "Tether"));
	AddButton(UnequipButton, LOCTEXT("Unequip", "Take off"));
	AddButton(SplitButton, LOCTEXT("Split", "Split"));
	AddButton(DiscardButton, LOCTEXT("Discard", "Discard"));
	Column->AddChildToVerticalBox(Buttons);

	FeedbackText = DAUIBuild::Text(Tree, FText::GetEmpty(), 14);
	FeedbackText->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(FeedbackText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	return Column;
}

void UDAUICharacterPanel::NativeConstruct()
{
	Super::NativeConstruct();
	UseButton->OnClicked.AddUniqueDynamic(this, &UDAUICharacterPanel::HandleUseClicked);
	EquipButton->OnClicked.AddUniqueDynamic(this, &UDAUICharacterPanel::HandleEquipClicked);
	TetherButton->OnClicked.AddUniqueDynamic(this, &UDAUICharacterPanel::HandleTetherClicked);
	UnequipButton->OnClicked.AddUniqueDynamic(this, &UDAUICharacterPanel::HandleUnequipClicked);
	SplitButton->OnClicked.AddUniqueDynamic(this, &UDAUICharacterPanel::HandleSplitClicked);
	DiscardButton->OnClicked.AddUniqueDynamic(this, &UDAUICharacterPanel::HandleDiscardClicked);
	Bind();
	bDirty = true;
}

void UDAUICharacterPanel::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UDAUICharacterPanel::OnPanelShown()
{
	Bind();
	ClearSelection();
	bDirty = true;
}

void UDAUICharacterPanel::Bind()
{
	UDAInventoryComponent* Inventory = GetInventory();
	if (Inventory && BoundInventory.Get() != Inventory)
	{
		Unbind();
		Inventory->OnSlotChanged.AddUniqueDynamic(this, &UDAUICharacterPanel::HandleInventoryChanged);
		Inventory->OnRequestRejected.AddUniqueDynamic(this, &UDAUICharacterPanel::HandleInventoryRejected);
		Inventory->OnItemUsed.AddUniqueDynamic(this, &UDAUICharacterPanel::HandleItemUsed);
		BoundInventory = Inventory;
	}
	UDAEquipmentComponent* Equipment = GetEquipment();
	if (Equipment && BoundEquipment.Get() != Equipment)
	{
		Equipment->OnSlotChanged.AddUniqueDynamic(this, &UDAUICharacterPanel::HandleEquipmentChanged);
		Equipment->OnRequestRejected.AddUniqueDynamic(this, &UDAUICharacterPanel::HandleEquipmentRejected);
		BoundEquipment = Equipment;
	}
}

void UDAUICharacterPanel::Unbind()
{
	if (UDAInventoryComponent* Inventory = BoundInventory.Get())
	{
		Inventory->OnSlotChanged.RemoveDynamic(this, &UDAUICharacterPanel::HandleInventoryChanged);
		Inventory->OnRequestRejected.RemoveDynamic(this, &UDAUICharacterPanel::HandleInventoryRejected);
		Inventory->OnItemUsed.RemoveDynamic(this, &UDAUICharacterPanel::HandleItemUsed);
	}
	if (UDAEquipmentComponent* Equipment = BoundEquipment.Get())
	{
		Equipment->OnSlotChanged.RemoveDynamic(this, &UDAUICharacterPanel::HandleEquipmentChanged);
		Equipment->OnRequestRejected.RemoveDynamic(this, &UDAUICharacterPanel::HandleEquipmentRejected);
	}
	BoundInventory.Reset();
	BoundEquipment.Reset();
}

void UDAUICharacterPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// The player state can arrive after the panel; bind as soon as it does.
	if (!BoundInventory.IsValid() || !BoundEquipment.IsValid())
	{
		Bind();
		bDirty = true;
	}
	if (bDirty)
	{
		bDirty = false;
		Redraw();
	}
}

void UDAUICharacterPanel::HandleInventoryChanged(int32 /*SlotIndex*/) { bDirty = true; }
void UDAUICharacterPanel::HandleEquipmentChanged(int32 /*SlotIndex*/) { bDirty = true; }

void UDAUICharacterPanel::HandleInventoryRejected(EDAInventoryResult Reason)
{
	SetFeedback(DAUIFormat::InventoryResult(Reason), true);
}

void UDAUICharacterPanel::HandleItemUsed(FName ItemId)
{
	SetFeedback(FText::Format(LOCTEXT("Used", "Used {0}."), ItemName(this, ItemId)), false);
}

void UDAUICharacterPanel::HandleEquipmentRejected(EDAEquipmentResult Reason)
{
	SetFeedback(DAUIFormat::EquipmentResult(Reason), true);
}

void UDAUICharacterPanel::SetFeedback(const FText& Text, bool bBad)
{
	if (FeedbackText)
	{
		FeedbackText->SetText(Text);
		FeedbackText->SetColorAndOpacity(FSlateColor(bBad ? DAUIBuild::BadColor() : DAUIBuild::DimTextColor()));
	}
}

void UDAUICharacterPanel::Redraw()
{
	const UDAInventoryComponent* Inventory = GetInventory();
	const UDAEquipmentComponent* Equipment = GetEquipment();
	if (!Inventory || !Equipment || !WidgetTree)
	{
		return;
	}

	// Bags.
	DAUIBuild::Clear(BagGrid);
	BagButtons.Reset();
	BagLabels.Reset();
	const TArray<FDAInventorySlot>& Slots = Inventory->GetInventory().Slots;
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		UTextBlock* Label = nullptr;
		UImage* Icon = nullptr;
		UDAUISlotButton* Button = DAUIBuild::ItemSlotButton(*WidgetTree, BagGroup, i, Icon, Label);
		Button->OnSlotClicked.AddDynamic(this, &UDAUICharacterPanel::HandleSlotButton);
		if (!Slots[i].IsEmpty())
		{
			const FDAItemProvenance& Mark = Slots[i].Provenance;
			Label->SetText(Mark.IsSet() && Mark.bRated
				? FText::Format(LOCTEXT("BagSlotRated", "{0}\n{1}"), ItemName(this, Slots[i].ItemId), DAUILoopText::QualityTier(Mark.Quality))
				: FText::Format(LOCTEXT("BagSlot", "{0}\nx{1}"), ItemName(this, Slots[i].ItemId), Slots[i].Count));
			if (Mark.IsSet())
			{
				Button->SetToolTipText(DAUILoopText::MakersMark(Mark));
			}
			DAUIBuild::SetItemIcon(Icon, this, Slots[i].ItemId);
		}
		BagGrid->AddChildToUniformGrid(Button, i / BagColumns, i % BagColumns);
		BagButtons.Add(Button);
		BagLabels.Add(Label);
	}

	// Gear.
	DAUIBuild::Clear(GearList);
	GearButtons.Reset();
	GearLabels.Reset();
	for (int32 i = 0; i < Equipment->NumSlots(); ++i)
	{
		const FDAEquipmentSlotDefinition Def = Equipment->GetSlotDefinition(i);
		const bool bTether = Equipment->IsTetherSlot(i);
		UTextBlock* Label = nullptr;
		UImage* Icon = nullptr;
		UDAUISlotButton* Button = DAUIBuild::ItemSlotButton(*WidgetTree, GearGroup, i, Icon, Label, 220.f, 36.f, 28.f);
		Button->OnSlotClicked.AddDynamic(this, &UDAUICharacterPanel::HandleSlotButton);
		const FName Item = Equipment->GetEquippedItem(i);
		const FText SlotName = FText::FromName(Def.SlotName);
		Label->SetText(Item.IsNone()
			? FText::Format(LOCTEXT("GearEmpty", "{0}: -"), SlotName)
			: FText::Format(LOCTEXT("GearFull", "{0}: {1}"), SlotName, ItemName(this, Item)));
		DAUIBuild::SetItemIcon(Icon, this, Item, 28.f);
		if (const FDAItemProvenance& Mark = Equipment->GetEquipment().GetProvenance(i); Mark.IsSet())
		{
			Button->SetToolTipText(DAUILoopText::MakersMark(Mark));
		}
		if (bTether)
		{
			Label->SetColorAndOpacity(FSlateColor(DAUIBuild::AccentColor()));
		}
		GearList->AddChildToVerticalBox(Button)->SetPadding(FMargin(0.f, 0.f, 0.f, bTether ? 3.f : 2.f));
		GearButtons.Add(Button);
		GearLabels.Add(Label);
	}

	// Weight.
	const float Weight = Inventory->GetTotalWeight();
	const float MaxWeight = Inventory->GetInventory().MaxWeight;
	WeightText->SetText(MaxWeight > 0.f
		? FText::Format(LOCTEXT("WeightMax", "Bags  {0} / {1} weight"), FText::AsNumber(Weight), FText::AsNumber(MaxWeight))
		: FText::Format(LOCTEXT("Weight", "Bags  {0} weight"), FText::AsNumber(Weight)));

	RefreshDetails();
}

void UDAUICharacterPanel::Select(int32 Group, int32 Index)
{
	SelectedGroup = Group;
	SelectedIndex = Index;
	bDiscardArmed = false;
	RefreshDetails();
}

void UDAUICharacterPanel::ClearSelection()
{
	Select(0, INDEX_NONE);
}

void UDAUICharacterPanel::RefreshDetails()
{
	// Highlight.
	for (int32 i = 0; i < BagButtons.Num(); ++i)
	{
		DAUIBuild::SetButtonColor(BagButtons[i], (SelectedGroup == BagGroup && SelectedIndex == i) ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
	}
	for (int32 i = 0; i < GearButtons.Num(); ++i)
	{
		DAUIBuild::SetButtonColor(GearButtons[i], (SelectedGroup == GearGroup && SelectedIndex == i) ? DAUIBuild::SelectedColor() : DAUIBuild::SlotColor());
	}

	// Text for the selection.
	FName ItemId;
	int32 Count = 0;
	int32 Wear = 0;
	FText Mark;
	FDAItemProvenance Provenance;
	if (SelectedGroup == BagGroup)
	{
		const UDAInventoryComponent* Inventory = GetInventory();
		const TArray<FDAInventorySlot>* Slots = Inventory ? &Inventory->GetInventory().Slots : nullptr;
		if (Slots && Slots->IsValidIndex(SelectedIndex) && !(*Slots)[SelectedIndex].IsEmpty())
		{
			ItemId = (*Slots)[SelectedIndex].ItemId;
			Count = (*Slots)[SelectedIndex].Count;
			Wear = (*Slots)[SelectedIndex].Wear;
			Provenance = (*Slots)[SelectedIndex].Provenance;
		}
	}
	else if (SelectedGroup == GearGroup)
	{
		if (const UDAEquipmentComponent* Equipment = GetEquipment())
		{
			ItemId = Equipment->GetEquippedItem(SelectedIndex);
			Count = ItemId.IsNone() ? 0 : 1;
			Wear = Equipment->GetEquipment().GetWear(SelectedIndex);
			Provenance = Equipment->GetEquipment().GetProvenance(SelectedIndex);
		}
	}
	Mark = DAUILoopText::MakersMark(Provenance);
	if (ItemId.IsNone())
	{
		// Selected slot emptied underneath us (a drop, a trade): forget it.
		if (SelectedGroup != 0)
		{
			SelectedGroup = 0;
			SelectedIndex = INDEX_NONE;
		}
		DetailText->SetText(LOCTEXT("Hint", "Click an item to select it."));
	}
	else
	{
		FText Description;
		float Weight = 0.f;
		bool bTetherOk = false;
		FText Durability;
		if (const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this))
		{
			if (const UDAItemDefinition* Def = Catalog->FindItemDefinition(ItemId))
			{
				Description = Def->Description;
				if (Def->Consumable.IsUsable())
				{
					Description = FText::Format(LOCTEXT("UseDetail", "{0}\n{1}"), Description, DAUIFormat::Consumable(Def->Consumable));
				}
				Weight = Def->Weight;
				bTetherOk = Def->bTetherEligible;
				const int32 MaxDurability = FDAQualityEffects::Get().MaxDurability(Def->MaxDurability, Provenance);
				if (Def->IsEquippable() && MaxDurability > 0)
				{
					Durability = FText::Format(LOCTEXT("Durability", "  - durability {0} / {1}"),
						FText::AsNumber(FDADurabilityRules::Remaining(Wear, MaxDurability)), FText::AsNumber(MaxDurability));
				}
			}
		}
		const FText Details = FText::Format(LOCTEXT("Detail", "{0} x{1}  (weight {2} each){3}{4}\n{5}"),
			ItemName(this, ItemId), Count, FText::AsNumber(Weight), Durability,
			bTetherOk ? LOCTEXT("TetherOk", "  - can be tethered") : FText::GetEmpty(), Description);
		DetailText->SetText(Mark.IsEmpty() ? Details : FText::Format(LOCTEXT("DetailMarked", "{0}\n{1}"), Details, Mark));
	}
	RefreshButtonStates();
}

void UDAUICharacterPanel::RefreshButtonStates()
{
	const bool bBag = SelectedGroup == BagGroup && SelectedIndex != INDEX_NONE;
	const bool bGear = SelectedGroup == GearGroup && SelectedIndex != INDEX_NONE;
	int32 Count = 0;
	bool bUsable = false;
	if (bBag)
	{
		if (const UDAInventoryComponent* Inventory = GetInventory())
		{
			const TArray<FDAInventorySlot>& Slots = Inventory->GetInventory().Slots;
			Count = Slots.IsValidIndex(SelectedIndex) ? Slots[SelectedIndex].Count : 0;
			const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
			const UDAItemDefinition* Def = Catalog && Count > 0 ? Catalog->FindItemDefinition(Slots[SelectedIndex].ItemId) : nullptr;
			bUsable = Def && Def->Consumable.IsUsable();
		}
	}
	UseButton->SetIsEnabled(bUsable);
	EquipButton->SetIsEnabled(bBag);
	TetherButton->SetIsEnabled(bBag);
	SplitButton->SetIsEnabled(bBag && DAUICharacterLogic::SplitCount(Count) > 0);
	DiscardButton->SetIsEnabled(bBag);
	UnequipButton->SetIsEnabled(bGear);
}

void UDAUICharacterPanel::HandleSlotButton(UDAUISlotButton* Button)
{
	UDAInventoryComponent* Inventory = GetInventory();
	UDAEquipmentComponent* Equipment = GetEquipment();
	if (!Button || !Inventory || !Equipment)
	{
		return;
	}
	const int32 Index = Button->Index;
	SetFeedback(FText::GetEmpty(), false);

	if (Button->Group == BagGroup)
	{
		const TArray<FDAInventorySlot>& Slots = Inventory->GetInventory().Slots;
		if (SelectedGroup == BagGroup && SelectedIndex != INDEX_NONE)
		{
			if (SelectedIndex == Index)
			{
				ClearSelection();
			}
			else if (Slots.IsValidIndex(SelectedIndex) && !Slots[SelectedIndex].IsEmpty())
			{
				Inventory->RequestMoveItem(SelectedIndex, Index, Slots[SelectedIndex].Count);
				ClearSelection();
			}
		}
		else if (SelectedGroup == GearGroup && SelectedIndex != INDEX_NONE)
		{
			Equipment->RequestUnequip(SelectedIndex, Index);
			ClearSelection();
		}
		else if (Slots.IsValidIndex(Index) && !Slots[Index].IsEmpty())
		{
			Select(BagGroup, Index);
		}
	}
	else if (Button->Group == GearGroup)
	{
		if (SelectedGroup == BagGroup && SelectedIndex != INDEX_NONE)
		{
			Equipment->RequestEquip(SelectedIndex, Index);
			ClearSelection();
		}
		else if (SelectedGroup == GearGroup && SelectedIndex != INDEX_NONE)
		{
			if (SelectedIndex == Index)
			{
				ClearSelection();
			}
			else
			{
				Equipment->RequestMoveEquipped(SelectedIndex, Index);
				ClearSelection();
			}
		}
		else if (!Equipment->GetEquippedItem(Index).IsNone())
		{
			Select(GearGroup, Index);
		}
	}
}

void UDAUICharacterPanel::HandleUseClicked()
{
	// The stack stays selected, so another one is a single click away.
	UDAInventoryComponent* Inventory = GetInventory();
	if (Inventory && SelectedGroup == BagGroup && SelectedIndex != INDEX_NONE)
	{
		bDiscardArmed = false;
		Inventory->RequestUseItem(SelectedIndex);
	}
}

void UDAUICharacterPanel::HandleEquipClicked()
{
	const UDAInventoryComponent* Inventory = GetInventory();
	UDAEquipmentComponent* Equipment = GetEquipment();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Inventory || !Equipment || !Catalog || SelectedGroup != BagGroup)
	{
		return;
	}
	const TArray<FDAInventorySlot>& Slots = Inventory->GetInventory().Slots;
	if (!Slots.IsValidIndex(SelectedIndex) || Slots[SelectedIndex].IsEmpty())
	{
		return;
	}
	const int32 Target = DAUICharacterLogic::FindEquipSlot(*Catalog, Equipment->GetLayout(), Equipment->GetEquipment(), Slots[SelectedIndex].ItemId);
	if (Target == INDEX_NONE)
	{
		SetFeedback(DAUIFormat::EquipmentResult(EDAEquipmentResult::NotEquippable), true);
		return;
	}
	Equipment->RequestEquip(SelectedIndex, Target);
	ClearSelection();
}

void UDAUICharacterPanel::HandleTetherClicked()
{
	const UDAInventoryComponent* Inventory = GetInventory();
	UDAEquipmentComponent* Equipment = GetEquipment();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Inventory || !Equipment || !Catalog || SelectedGroup != BagGroup)
	{
		return;
	}
	const TArray<FDAInventorySlot>& Slots = Inventory->GetInventory().Slots;
	if (!Slots.IsValidIndex(SelectedIndex) || Slots[SelectedIndex].IsEmpty())
	{
		return;
	}
	const int32 Target = DAUICharacterLogic::FindTetherSlot(*Catalog, Equipment->GetLayout(), Equipment->GetEquipment(), Slots[SelectedIndex].ItemId);
	if (Target == INDEX_NONE)
	{
		SetFeedback(LOCTEXT("NoTether", "No free Tether slot takes that item."), true);
		return;
	}
	Equipment->RequestEquip(SelectedIndex, Target);
	ClearSelection();
}

void UDAUICharacterPanel::HandleUnequipClicked()
{
	UDAEquipmentComponent* Equipment = GetEquipment();
	if (Equipment && SelectedGroup == GearGroup && SelectedIndex != INDEX_NONE)
	{
		Equipment->RequestUnequip(SelectedIndex, INDEX_NONE);
		ClearSelection();
	}
}

void UDAUICharacterPanel::HandleSplitClicked()
{
	UDAInventoryComponent* Inventory = GetInventory();
	if (!Inventory || SelectedGroup != BagGroup)
	{
		return;
	}
	const TArray<FDAInventorySlot>& Slots = Inventory->GetInventory().Slots;
	if (!Slots.IsValidIndex(SelectedIndex))
	{
		return;
	}
	const int32 Amount = DAUICharacterLogic::SplitCount(Slots[SelectedIndex].Count);
	const int32 Empty = DAUICharacterLogic::FindEmptyBagSlot(Slots);
	if (Amount <= 0)
	{
		return;
	}
	if (Empty == INDEX_NONE)
	{
		SetFeedback(DAUIFormat::InventoryResult(EDAInventoryResult::NotEnoughSpace), true);
		return;
	}
	Inventory->RequestMoveItem(SelectedIndex, Empty, Amount);
	ClearSelection();
}

void UDAUICharacterPanel::HandleDiscardClicked()
{
	UDAInventoryComponent* Inventory = GetInventory();
	if (!Inventory || SelectedGroup != BagGroup)
	{
		return;
	}
	const TArray<FDAInventorySlot>& Slots = Inventory->GetInventory().Slots;
	if (!Slots.IsValidIndex(SelectedIndex) || Slots[SelectedIndex].IsEmpty())
	{
		return;
	}
	if (!bDiscardArmed)
	{
		bDiscardArmed = true;
		SetFeedback(LOCTEXT("ConfirmDiscard", "Click Discard again to destroy this stack."), true);
		return;
	}
	Inventory->RequestDiscardFromSlot(SelectedIndex, Slots[SelectedIndex].Count);
	SetFeedback(FText::GetEmpty(), false);
	ClearSelection();
}

#undef LOCTEXT_NAMESPACE
