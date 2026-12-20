// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAEquipment.h"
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

	/**
	 * Puts one ItemId into Inventory. With bExactSlot, only into PreferredSlot (empty, or same item with stack room).
	 * Otherwise PreferredSlot is tried first when it is empty, then anywhere it fits.
	 * Weight: refuses only if the result is over the limit and heavier than BaselineWeight, so a swap never
	 * pushes an inventory further over its limit but an already heavy inventory can still be rearranged.
	 */
	EDAEquipmentResult PlaceOne(const FDAItemCatalog& Catalog, FDAInventory& Inventory, FName ItemId, const FDAItemProvenance& Provenance,
		int32 PreferredSlot, bool bExactSlot, double BaselineWeight)
	{
		const UDAItemDefinition* Def = Catalog.FindItemDefinition(ItemId);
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
				Slot.Clear();
				Slot.ItemId = ItemId;
				Slot.Count = 1;
				Slot.Provenance = Provenance;
				bPlaced = true;
			}
			else if (bExactSlot)
			{
				// A marked item is one particular item: it only goes into an empty slot.
				if (Slot.ItemId != ItemId || Provenance.IsSet() || Slot.HasProvenance())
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
			// Weight is judged below with the baseline rule, so let AddItem place it without its own weight check.
			const float SavedMaxWeight = Working.MaxWeight;
			Working.MaxWeight = 0.f;
			FDAInventorySlot Stack(ItemId, 1);
			Stack.Provenance = Provenance;
			const EDAInventoryResult AddResult = Working.AddStack(Catalog, Stack);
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
	Provenance.Reset();
	Provenance.SetNum(Items.Num());
}

const FDAItemProvenance& FDAEquipment::GetProvenance(int32 SlotIndex) const
{
	static const FDAItemProvenance Unmarked;
	return (IsValidSlot(SlotIndex) && !Items[SlotIndex].IsNone() && Provenance.IsValidIndex(SlotIndex)) ? Provenance[SlotIndex] : Unmarked;
}

bool FDAEquipment::SetProvenance(int32 SlotIndex, const FDAItemProvenance& InProvenance)
{
	if (!IsValidSlot(SlotIndex) || Items[SlotIndex].IsNone())
	{
		return false;
	}
	if (Provenance.Num() < Items.Num())
	{
		Provenance.SetNum(Items.Num());
	}
	Provenance[SlotIndex] = InProvenance;
	return true;
}

bool FDAEquipment::operator==(const FDAEquipment& Other) const
{
	if (Items != Other.Items)
	{
		return false;
	}
	// Compare marks through GetProvenance so a missing entry and an unset one count the same.
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (GetProvenance(Index) != Other.GetProvenance(Index))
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
		const EDAEquipmentResult Placed = DAEquipmentPrivate::PlaceOne(Catalog, WorkingInventory, OldItem, GetProvenance(EquipSlot),
			InventorySlot, /*bExactSlot*/ false, BaselineWeight);
		if (Placed != EDAEquipmentResult::Success)
		{
			return Placed;
		}
	}

	Inventory = MoveTemp(WorkingInventory);
	Items[EquipSlot] = NewItem;
	SetProvenance(EquipSlot, NewProvenance);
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
	const EDAEquipmentResult Placed = DAEquipmentPrivate::PlaceOne(Catalog, Inventory, Item, GetProvenance(EquipSlot), InventorySlot, bExactSlot, BaselineWeight);
	if (Placed != EDAEquipmentResult::Success)
	{
		return Placed;
	}
	SetProvenance(EquipSlot, FDAItemProvenance());
	Items[EquipSlot] = NAME_None;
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

	const FDAItemProvenance MovingMark = GetProvenance(FromSlot);
	const FDAItemProvenance DisplacedMark = GetProvenance(ToSlot);
	Items[ToSlot] = Moving;
	Items[FromSlot] = Displaced;
	if (Provenance.Num() < Items.Num())
	{
		Provenance.SetNum(Items.Num());
	}
	Provenance[ToSlot] = MovingMark;
	Provenance[FromSlot] = Displaced.IsNone() ? FDAItemProvenance() : DisplacedMark;
	return EDAEquipmentResult::Success;
}

EDAEquipmentResult FDAEquipment::RemoveFromSlot(int32 SlotIndex, FName& OutItemId)
{
	FDAItemProvenance Ignored;
	return RemoveFromSlot(SlotIndex, OutItemId, Ignored);
}

EDAEquipmentResult FDAEquipment::RemoveFromSlot(int32 SlotIndex, FName& OutItemId, FDAItemProvenance& OutProvenance)
{
	OutItemId = NAME_None;
	OutProvenance.Reset();
	if (!IsValidSlot(SlotIndex))
	{
		return EDAEquipmentResult::InvalidSlot;
	}
	if (Items[SlotIndex].IsNone())
	{
		return EDAEquipmentResult::EmptySlot;
	}
	OutItemId = Items[SlotIndex];
	OutProvenance = GetProvenance(SlotIndex);
	SetProvenance(SlotIndex, FDAItemProvenance());
	Items[SlotIndex] = NAME_None;
	return EDAEquipmentResult::Success;
}

#undef LOCTEXT_NAMESPACE
