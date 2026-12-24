// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAEquipment.h"
#include "Crafting/DAQualityEffects.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "DAEquipment"

namespace DAEquipmentPrivate
{
	/** Same tolerance the inventory uses for summed weights. */
	constexpr float WeightTolerance = 1.e-3f;

	/** Kuhn's matching step: tries to give Tether item T an empty regular slot, moving earlier claims along if needed. */
	bool TryClaimSlot(int32 T, const TArray<TArray<int32>>& Options, TArray<int32>& ClaimedBy, TArray<bool>& Visited)
	{
		for (const int32 R : Options[T])
		{
			if (Visited[R])
			{
				continue;
			}
			Visited[R] = true;
			if (ClaimedBy[R] == INDEX_NONE || TryClaimSlot(ClaimedBy[R], Options, ClaimedBy, Visited))
			{
				ClaimedBy[R] = T;
				return true;
			}
		}
		return false;
	}

	EDAEquipmentResult FromInventoryResult(EDAInventoryResult Result)
	{
		switch (Result)
		{
		case EDAInventoryResult::Success:        return EDAEquipmentResult::Success;
		case EDAInventoryResult::UnknownItem:    return EDAEquipmentResult::UnknownItem;
		case EDAInventoryResult::InvalidSlot:    return EDAEquipmentResult::InvalidInventorySlot;
		case EDAInventoryResult::NotEnoughSpace: return EDAEquipmentResult::NotEnoughSpace;
		case EDAInventoryResult::OverWeight:     return EDAEquipmentResult::OverWeight;
		case EDAInventoryResult::SlotOccupied:   return EDAEquipmentResult::SlotOccupied;
		case EDAInventoryResult::NoAuthority:    return EDAEquipmentResult::NoAuthority;
		default:                                 return EDAEquipmentResult::EmptySlot;
		}
	}

	/** What EquipSlot holds, as the bag slot it would take. */
	FDAInventorySlot WornItem(const FDAEquipment& Equipment, int32 EquipSlot)
	{
		FDAInventorySlot Item(Equipment.GetItem(EquipSlot), 1, Equipment.GetWear(EquipSlot));
		Item.Provenance = Equipment.GetProvenance(EquipSlot);
		return Item;
	}

	/**
	 * Puts Item (a count of 1, with its wear and mark) into Inventory. With bExactSlot, only into PreferredSlot (empty, or a stack it can join).
	 * Otherwise PreferredSlot is tried first when it is empty, then anywhere it fits.
	 * Weight: refuses only if the result is over the limit and heavier than BaselineWeight, so a swap never
	 * pushes an inventory further over its limit but an already heavy inventory can still be rearranged.
	 */
	EDAEquipmentResult PlaceOne(const FDAItemCatalog& Catalog, FDAInventory& Inventory, const FDAInventorySlot& Item, int32 PreferredSlot, bool bExactSlot, double BaselineWeight)
	{
		const UDAItemDefinition* Def = Catalog.FindItemDefinition(Item.ItemId);
		FDAInventory Working = Inventory;

		const bool bTryPreferred = Working.IsValidSlot(PreferredSlot);
		if (bExactSlot && !bTryPreferred)
		{
			return EDAEquipmentResult::InvalidInventorySlot;
		}

		bool bPlaced = false;
		if (bTryPreferred)
		{
			FDAInventorySlot& Slot = Working.Slots[PreferredSlot];
			if (Slot.IsEmpty())
			{
				// An empty slot takes the item even if its definition was retired, so it can always come off.
				Slot = Item;
				bPlaced = true;
			}
			else if (bExactSlot)
			{
				if (Item.HasProvenance() || !Slot.StacksWith(Item.ItemId, Item.Wear))
				{
					return EDAEquipmentResult::SlotOccupied;
				}
				if (!Def)
				{
					return EDAEquipmentResult::UnknownItem;
				}
				if (Slot.Count >= FMath::Max(1, Def->MaxStack))
				{
					return EDAEquipmentResult::NotEnoughSpace;
				}
				++Slot.Count;
				bPlaced = true;
			}
		}

		if (!bPlaced)
		{
			// Weight is judged below with the baseline rule, so let AddStack place it without its own weight check.
			const float SavedMaxWeight = Working.MaxWeight;
			Working.MaxWeight = 0.f;
			const EDAInventoryResult AddResult = Working.AddStack(Catalog, Item);
			Working.MaxWeight = SavedMaxWeight;
			if (AddResult != EDAInventoryResult::Success)
			{
				return FromInventoryResult(AddResult);
			}
		}

		if (Working.MaxWeight > 0.f)
		{
			const double NewWeight = Working.GetTotalWeight(Catalog);
			if (NewWeight > Working.MaxWeight + WeightTolerance && NewWeight > BaselineWeight + WeightTolerance)
			{
				return EDAEquipmentResult::OverWeight;
			}
		}

		Inventory = MoveTemp(Working);
		return EDAEquipmentResult::Success;
	}
}

// ---- FDAEquipmentLayout ----

int32 FDAEquipmentLayout::NumTetherSlots() const
{
	int32 Count = 0;
	for (const FDAEquipmentSlotDefinition& Slot : Slots)
	{
		Count += Slot.bTether ? 1 : 0;
	}
	return Count;
}

FDAEquipmentLayout FDAEquipmentLayout::MakeDefault()
{
	using namespace DAEquipmentTags;

	FDAEquipmentLayout Layout;
	auto AddSlot = [&Layout](const TCHAR* Name, const FGameplayTag& Accepts, bool bTether, bool bVisible)
	{
		Layout.Slots.Emplace(FName(Name), FGameplayTagContainer(Accepts), bTether, bVisible);
	};

	AddSlot(TEXT("Head"), Equip_Slot_Head, false, true);
	AddSlot(TEXT("Chest"), Equip_Slot_Chest, false, true);
	AddSlot(TEXT("Hands"), Equip_Slot_Hands, false, true);
	AddSlot(TEXT("Legs"), Equip_Slot_Legs, false, true);
	AddSlot(TEXT("Feet"), Equip_Slot_Feet, false, true);
	AddSlot(TEXT("MainHand"), Equip_Slot_MainHand, false, true);
	AddSlot(TEXT("OffHand"), Equip_Slot_OffHand, false, true);
	AddSlot(TEXT("Neck"), Equip_Slot_Neck, false, true);
	AddSlot(TEXT("Ring1"), Equip_Slot_Ring, false, true);
	AddSlot(TEXT("Ring2"), Equip_Slot_Ring, false, true);

	// Tether slots take any eligible gear. Hidden from other players so nobody can read off what will not drop.
	for (int32 Index = 1; Index <= ExpectedTetherSlots; ++Index)
	{
		const FString Name = FString::Printf(TEXT("Tether%d"), Index);
		AddSlot(*Name, Equip_Slot, true, false);
	}
	return Layout;
}

#if WITH_EDITOR
EDataValidationResult UDAEquipmentLayoutAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}

	if (Layout.Slots.IsEmpty() || Layout.Slots.Num() > FDAEquipmentLayout::MaxSlots)
	{
		Context.AddError(FText::Format(LOCTEXT("BadSlotCount", "A layout needs between 1 and {0} slots."), FDAEquipmentLayout::MaxSlots));
		Result = EDataValidationResult::Invalid;
	}

	TSet<FName> Names;
	for (int32 Index = 0; Index < Layout.Slots.Num(); ++Index)
	{
		const FDAEquipmentSlotDefinition& Slot = Layout.Slots[Index];
		if (Slot.AcceptedItemSlots.IsEmpty())
		{
			Context.AddError(FText::Format(LOCTEXT("NoAccepted", "Slot {0} accepts no gear types."), Index));
			Result = EDataValidationResult::Invalid;
		}
		bool bAlreadyThere = false;
		Names.Add(Slot.SlotName, &bAlreadyThere);
		if (bAlreadyThere || Slot.SlotName.IsNone())
		{
			Context.AddWarning(FText::Format(LOCTEXT("BadName", "Slot {0} has an empty or repeated name."), Index));
		}
	}

	if (Layout.NumTetherSlots() != FDAEquipmentLayout::ExpectedTetherSlots)
	{
		Context.AddWarning(FText::Format(LOCTEXT("TetherCount", "The design calls for {0} Tether slots; this layout has {1}."),
			FDAEquipmentLayout::ExpectedTetherSlots, Layout.NumTetherSlots()));
	}
	return Result;
}
#endif

// ---- FDAEquipment ----

void FDAEquipment::Initialize(const FDAEquipmentLayout& Layout)
{
	Items.Reset();
	Items.SetNum(FMath::Clamp(Layout.NumSlots(), 0, FDAEquipmentLayout::MaxSlots));
	Wear.Reset();
	Wear.SetNumZeroed(Items.Num());
	Provenance.Reset();
	Provenance.SetNum(Items.Num());
}

const FDAItemProvenance& FDAEquipment::GetProvenance(int32 SlotIndex) const
{
	static const FDAItemProvenance Unmarked;
	return !IsSlotEmpty(SlotIndex) && Provenance.IsValidIndex(SlotIndex) ? Provenance[SlotIndex] : Unmarked;
}

void FDAEquipment::SetProvenance(int32 SlotIndex, const FDAItemProvenance& NewProvenance)
{
	if (IsSlotEmpty(SlotIndex))
	{
		return;
	}
	if (Provenance.Num() != Items.Num())
	{
		Provenance.SetNum(Items.Num());
	}
	Provenance[SlotIndex] = NewProvenance;
}

void FDAEquipment::SetWear(int32 SlotIndex, int32 NewWear)
{
	if (IsSlotEmpty(SlotIndex))
	{
		return;
	}
	if (Wear.Num() != Items.Num())
	{
		Wear.SetNumZeroed(Items.Num());
	}
	Wear[SlotIndex] = FMath::Max(0, NewWear);
}

void FDAEquipment::PutInSlot(int32 SlotIndex, FName ItemId, int32 NewWear, const FDAItemProvenance& NewProvenance)
{
	// While the old item is still there, so an emptied slot leaves nothing behind.
	SetWear(SlotIndex, 0);
	SetProvenance(SlotIndex, FDAItemProvenance());
	Items[SlotIndex] = ItemId;
	SetWear(SlotIndex, NewWear);
	SetProvenance(SlotIndex, NewProvenance);
}

bool FDAEquipment::operator==(const FDAEquipment& Other) const
{
	if (Items != Other.Items)
	{
		return false;
	}
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (GetWear(Index) != Other.GetWear(Index) || GetProvenance(Index) != Other.GetProvenance(Index))
		{
			return false;
		}
	}
	return true;
}

EDAEquipmentResult FDAEquipment::CanItemGoInSlot(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, FName ItemId, int32 SlotIndex)
{
	if (!Layout.IsValidSlot(SlotIndex))
	{
		return EDAEquipmentResult::InvalidSlot;
	}
	const UDAItemDefinition* Def = ItemId.IsNone() ? nullptr : Catalog.FindItemDefinition(ItemId);
	if (!Def)
	{
		return EDAEquipmentResult::UnknownItem;
	}
	if (!Def->EquipSlot.IsValid())
	{
		return EDAEquipmentResult::NotEquippable;
	}
	const FDAEquipmentSlotDefinition& SlotDef = Layout.Slots[SlotIndex];
	if (!Def->EquipSlot.MatchesAny(SlotDef.AcceptedItemSlots))
	{
		return EDAEquipmentResult::WrongSlotType;
	}
	if (SlotDef.bTether && !Def->bTetherEligible)
	{
		return EDAEquipmentResult::NotTetherEligible;
	}
	return EDAEquipmentResult::Success;
}

void FDAEquipment::GetProtectedItems(const FDAEquipmentLayout& Layout, TArray<FName>& OutItemIds) const
{
	OutItemIds.Reset();
	if (!MatchesLayout(Layout))
	{
		return;
	}
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (!Items[Index].IsNone() && IsProtectedSlot(Layout, Index))
		{
			OutItemIds.Add(Items[Index]);
		}
	}
}

void FDAEquipment::GetUnprotectedOccupiedSlots(const FDAEquipmentLayout& Layout, TArray<int32>& OutSlotIndices) const
{
	OutSlotIndices.Reset();
	if (!MatchesLayout(Layout))
	{
		return;
	}
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (!Items[Index].IsNone() && !IsProtectedSlot(Layout, Index))
		{
			OutSlotIndices.Add(Index);
		}
	}
}

float FDAEquipment::GetArmourResistance(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, const FDAQualityEffects& Effects) const
{
	if (!Effects.bEnabled || !MatchesLayout(Layout))
	{
		return 1.f;
	}
	FGameplayTagContainer BodySlots;
	BodySlots.AddTag(DAEquipmentTags::Equip_Slot_Head);
	BodySlots.AddTag(DAEquipmentTags::Equip_Slot_Chest);
	BodySlots.AddTag(DAEquipmentTags::Equip_Slot_Hands);
	BodySlots.AddTag(DAEquipmentTags::Equip_Slot_Legs);
	BodySlots.AddTag(DAEquipmentTags::Equip_Slot_Feet);

	TArray<bool> Active;
	GetStatActiveSlots(Catalog, Layout, Active);
	int32 NumBodySlots = 0;
	float Total = 0.f;
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (!Layout.Slots[Index].bTether && Layout.Slots[Index].AcceptedItemSlots.HasAny(BodySlots))
		{
			++NumBodySlots;
			Total += 1.f;
		}
		const UDAItemDefinition* Def = Active[Index] ? Catalog.FindItemDefinition(Items[Index]) : nullptr;
		if (Def && Def->ArmourClass != EDAArmourClass::None && Def->EquipSlot.MatchesAny(BodySlots))
		{
			Total += Effects.Multiplier(Effects.ArmourResistance, GetProvenance(Index)) - 1.f;
		}
	}
	return NumBodySlots > 0 ? FMath::Max(FDAQualityCurve::MinMultiplier, Total / static_cast<float>(NumBodySlots)) : 1.f;
}

void FDAEquipment::GetStatActiveSlots(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, TArray<bool>& OutActive) const
{
	OutActive.Init(false, Items.Num());
	if (!MatchesLayout(Layout))
	{
		return;
	}

	TArray<int32> FilledTether;
	TArray<int32> EmptyRegular;
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const bool bEmpty = Items[Index].IsNone();
		if (Layout.Slots[Index].bTether)
		{
			if (!bEmpty)
			{
				FilledTether.Add(Index);
			}
		}
		else if (bEmpty)
		{
			EmptyRegular.Add(Index);
		}
		else
		{
			OutActive[Index] = true;
		}
	}
	if (FilledTether.IsEmpty() || EmptyRegular.IsEmpty())
	{
		return;
	}

	// For each Tether item, the empty regular slots (by position in EmptyRegular) it could stand in for.
	TArray<TArray<int32>> Options;
	Options.SetNum(FilledTether.Num());
	for (int32 T = 0; T < FilledTether.Num(); ++T)
	{
		const UDAItemDefinition* Def = Catalog.FindItemDefinition(Items[FilledTether[T]]);
		if (!Def || !Def->EquipSlot.IsValid())
		{
			continue;
		}
		for (int32 R = 0; R < EmptyRegular.Num(); ++R)
		{
			if (Def->EquipSlot.MatchesAny(Layout.Slots[EmptyRegular[R]].AcceptedItemSlots))
			{
				Options[T].Add(R);
			}
		}
	}

	// Give each Tether item its own empty regular slot, Tether slots in layout order. Augmenting paths let a later
	// item take a slot an earlier one could do without, but never unseat an earlier item, so the result is stable.
	TArray<int32> ClaimedBy;
	ClaimedBy.Init(INDEX_NONE, EmptyRegular.Num());
	for (int32 T = 0; T < FilledTether.Num(); ++T)
	{
		TArray<bool> Visited;
		Visited.Init(false, EmptyRegular.Num());
		DAEquipmentPrivate::TryClaimSlot(T, Options, ClaimedBy, Visited);
	}
	for (int32 R = 0; R < EmptyRegular.Num(); ++R)
	{
		if (ClaimedBy[R] != INDEX_NONE)
		{
			OutActive[FilledTether[ClaimedBy[R]]] = true;
		}
	}
}

EDAEquipmentResult FDAEquipment::EquipFromInventory(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, FDAInventory& Inventory, int32 InventorySlot, int32 EquipSlot)
{
	if (!MatchesLayout(Layout) || !IsValidSlot(EquipSlot))
	{
		return EDAEquipmentResult::InvalidSlot;
	}
	if (!Inventory.IsValidSlot(InventorySlot))
	{
		return EDAEquipmentResult::InvalidInventorySlot;
	}
	const FDAInventorySlot& Source = Inventory.Slots[InventorySlot];
	if (Source.IsEmpty())
	{
		return EDAEquipmentResult::EmptySlot;
	}
	const FName NewItem = Source.ItemId;
	const int32 NewWear = Source.Wear;
	const FDAItemProvenance NewProvenance = Source.Provenance;
	const EDAEquipmentResult Fit = CanItemGoInSlot(Catalog, Layout, NewItem, EquipSlot);
	if (Fit != EDAEquipmentResult::Success)
	{
		return Fit;
	}

	const double BaselineWeight = Inventory.MaxWeight > 0.f ? Inventory.GetTotalWeight(Catalog) : 0.0;
	FDAInventory WorkingInventory = Inventory;
	const EDAInventoryResult Taken = WorkingInventory.RemoveFromSlot(InventorySlot, 1);
	if (Taken != EDAInventoryResult::Success)
	{
		return DAEquipmentPrivate::FromInventoryResult(Taken);
	}

	const FName OldItem = Items[EquipSlot];
	if (!OldItem.IsNone())
	{
		const EDAEquipmentResult Placed = DAEquipmentPrivate::PlaceOne(Catalog, WorkingInventory, DAEquipmentPrivate::WornItem(*this, EquipSlot), InventorySlot, /*bExactSlot*/ false, BaselineWeight);
		if (Placed != EDAEquipmentResult::Success)
		{
			return Placed;
		}
	}

	Inventory = MoveTemp(WorkingInventory);
	PutInSlot(EquipSlot, NewItem, NewWear, NewProvenance);
	return EDAEquipmentResult::Success;
}

EDAEquipmentResult FDAEquipment::UnequipToInventory(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, FDAInventory& Inventory, int32 EquipSlot, int32 InventorySlot)
{
	if (!MatchesLayout(Layout) || !IsValidSlot(EquipSlot))
	{
		return EDAEquipmentResult::InvalidSlot;
	}
	const FName Item = Items[EquipSlot];
	if (Item.IsNone())
	{
		return EDAEquipmentResult::EmptySlot;
	}
	const bool bExactSlot = InventorySlot != INDEX_NONE;
	if (bExactSlot && !Inventory.IsValidSlot(InventorySlot))
	{
		return EDAEquipmentResult::InvalidInventorySlot;
	}

	const double BaselineWeight = Inventory.MaxWeight > 0.f ? Inventory.GetTotalWeight(Catalog) : 0.0;
	const EDAEquipmentResult Placed = DAEquipmentPrivate::PlaceOne(Catalog, Inventory, DAEquipmentPrivate::WornItem(*this, EquipSlot), InventorySlot, bExactSlot, BaselineWeight);
	if (Placed != EDAEquipmentResult::Success)
	{
		return Placed;
	}
	PutInSlot(EquipSlot, NAME_None, 0, FDAItemProvenance());
	return EDAEquipmentResult::Success;
}

EDAEquipmentResult FDAEquipment::MoveEquipped(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, int32 FromSlot, int32 ToSlot)
{
	if (!MatchesLayout(Layout) || !IsValidSlot(FromSlot) || !IsValidSlot(ToSlot) || FromSlot == ToSlot)
	{
		return EDAEquipmentResult::InvalidSlot;
	}
	const FName Moving = Items[FromSlot];
	if (Moving.IsNone())
	{
		return EDAEquipmentResult::EmptySlot;
	}
	const EDAEquipmentResult Fit = CanItemGoInSlot(Catalog, Layout, Moving, ToSlot);
	if (Fit != EDAEquipmentResult::Success)
	{
		return Fit;
	}
	const FName Displaced = Items[ToSlot];
	if (!Displaced.IsNone())
	{
		const EDAEquipmentResult BackFit = CanItemGoInSlot(Catalog, Layout, Displaced, FromSlot);
		if (BackFit != EDAEquipmentResult::Success)
		{
			return BackFit;
		}
	}

	const int32 MovingWear = GetWear(FromSlot);
	const int32 DisplacedWear = GetWear(ToSlot);
	const FDAItemProvenance MovingProvenance = GetProvenance(FromSlot);
	const FDAItemProvenance DisplacedProvenance = GetProvenance(ToSlot);
	PutInSlot(ToSlot, Moving, MovingWear, MovingProvenance);
	PutInSlot(FromSlot, Displaced, DisplacedWear, DisplacedProvenance);
	return EDAEquipmentResult::Success;
}

EDAEquipmentResult FDAEquipment::RemoveFromSlot(int32 SlotIndex, FName& OutItemId, int32* OutWear, FDAItemProvenance* OutProvenance)
{
	OutItemId = NAME_None;
	if (OutWear)
	{
		*OutWear = GetWear(SlotIndex);
	}
	if (OutProvenance)
	{
		*OutProvenance = GetProvenance(SlotIndex);
	}
	if (!IsValidSlot(SlotIndex))
	{
		return EDAEquipmentResult::InvalidSlot;
	}
	if (Items[SlotIndex].IsNone())
	{
		return EDAEquipmentResult::EmptySlot;
	}
	OutItemId = Items[SlotIndex];
	PutInSlot(SlotIndex, NAME_None, 0, FDAItemProvenance());
	return EDAEquipmentResult::Success;
}

#undef LOCTEXT_NAMESPACE
