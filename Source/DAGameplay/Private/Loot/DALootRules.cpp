// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loot/DALootRules.h"

EDALootResult FDALootRules::CheckAccess(const FDALootAccessContext& Context)
{
	if (!Context.bContainerExists)
	{
		return EDALootResult::NoContainer;
	}
	if (!Context.bLooterHasBody)
	{
		return EDALootResult::OutOfRange;
	}
	if (!Context.bLooterAlive)
	{
		return EDALootResult::LooterDead;
	}
	// NaN distances or ranges fail this comparison and are refused.
	const double MaxRange = FMath::Max(0.0, Context.MaxRange);
	if (!(Context.DistanceSquared <= MaxRange * MaxRange))
	{
		return EDALootResult::OutOfRange;
	}
	if (Context.Now < Context.ExclusiveUntil && !Context.bLooterIsVictim && !Context.bLooterIsKiller && !Context.bLooterSharesKillerWindow)
	{
		return EDALootResult::NotAllowedYet;
	}
	return EDALootResult::Success;
}

EDALootResult FDALootRules::FromInventoryResult(EDAInventoryResult Result)
{
	switch (Result)
	{
	case EDAInventoryResult::Success:        return EDALootResult::Success;
	case EDAInventoryResult::UnknownItem:    return EDALootResult::UnknownItem;
	case EDAInventoryResult::InvalidSlot:    return EDALootResult::InvalidSlot;
	case EDAInventoryResult::NotEnoughSpace: return EDALootResult::NotEnoughSpace;
	case EDAInventoryResult::OverWeight:     return EDALootResult::OverWeight;
	case EDAInventoryResult::NoAuthority:    return EDALootResult::NoAuthority;
	default:                                 return EDALootResult::NotEnoughSpace;
	}
}

EDALootResult FDALootRules::TakeSlot(const FDAItemCatalog& Catalog, FDAInventory& Container, FDAInventory& Looter, int32 SlotIndex,
	const FDAProvenanceEvent& Event)
{
	if (!Container.IsValidSlot(SlotIndex))
	{
		return EDALootResult::InvalidSlot;
	}
	FDAInventorySlot Stack = Container.Slots[SlotIndex];
	if (Stack.IsEmpty())
	{
		return EDALootResult::EmptySlot;
	}

	FDAItemProvenanceRules::RecordEvent(Stack.Provenance, Event);

	// Add on a copy so a refusal leaves the looter untouched, then empty the container slot.
	FDAInventory WorkingLooter = Looter;
	const EDAInventoryResult Added = WorkingLooter.AddStack(Catalog, Stack);
	if (Added != EDAInventoryResult::Success)
	{
		return FromInventoryResult(Added);
	}
	Looter = MoveTemp(WorkingLooter);
	Container.Slots[SlotIndex].Clear();
	return EDALootResult::Success;
}

EDALootResult FDALootRules::TakeAll(const FDAItemCatalog& Catalog, FDAInventory& Container, FDAInventory& Looter, int32* OutStacksTaken,
	const FDAProvenanceEvent& Event)
{
	int32 Taken = 0;
	EDALootResult FirstFailure = EDALootResult::EmptySlot;
	bool bSawFailure = false;
	for (int32 SlotIndex = 0; SlotIndex < Container.NumSlots(); ++SlotIndex)
	{
		if (Container.Slots[SlotIndex].IsEmpty())
		{
			continue;
		}
		const EDALootResult Result = TakeSlot(Catalog, Container, Looter, SlotIndex, Event);
		if (Result == EDALootResult::Success)
		{
			++Taken;
		}
		else if (!bSawFailure)
		{
			FirstFailure = Result;
			bSawFailure = true;
		}
	}
	if (OutStacksTaken)
	{
		*OutStacksTaken = Taken;
	}
	return Taken > 0 ? EDALootResult::Success : FirstFailure;
}
