// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcSharing.h"
#include "DANpcArchetype.h"
#include "DANpcSimulation.h"
#include "Items/DAInventory.h"

namespace DANpcSharingPrivate
{
	/** Hunger the NPC's own food in hand would restore. */
	double HungerCover(const UDANpcArchetype& Archetype, const FDANpcRecord& Npc)
	{
		double Cover = 0.0;
		for (const FDANpcConsumable& Food : Archetype.Consumables)
		{
			if (Food.Need == EDANeed::Hunger && Food.Restore > 0.f)
			{
				Cover += static_cast<double>(Npc.Inventory.CountItem(Food.GetItemId())) * Food.Restore;
			}
		}
		return Cover;
	}

	/** Hunger the NPC keeps in hand for itself before it gives anything away. */
	double OwnStock(const UDANpcArchetype& Archetype)
	{
		return static_cast<double>(FMath::Max(0.f, Archetype.Hunger.DecayPerSimHour)) * FMath::Max(0.f, Archetype.TradePolicy.FoodStockSimHours);
	}

	/** How much Hunger one unit of ItemId restores for this archetype, 0 if it doesn't eat it. */
	float RestoreOf(const UDANpcArchetype& Archetype, FName ItemId)
	{
		for (const FDANpcConsumable& Food : Archetype.Consumables)
		{
			if (Food.Need == EDANeed::Hunger && Food.GetItemId() == ItemId)
			{
				return FMath::Max(0.f, Food.Restore);
			}
		}
		return 0.f;
	}
}

FDANpcShareStats FDANpcSharing::ShareFood(const FDAItemCatalog& Catalog, const FDANpcArchetypeSource& Archetypes, FDANpcSimulation& Npcs)
{
	FDANpcShareStats Stats;
	const TArray<FDANpcRecord>& Records = Npcs.GetNpcs();

	// Living NPCs by home region, in ID order (records are kept in ID order), and the food each holds, worked out once.
	TMap<FName, TArray<int32>> ByRegion;
	TArray<const UDANpcArchetype*> ArchetypeOf;
	TArray<double> Cover;
	ArchetypeOf.SetNumZeroed(Records.Num());
	Cover.SetNumZeroed(Records.Num());
	for (int32 Index = 0; Index < Records.Num(); ++Index)
	{
		const FDANpcRecord& Npc = Records[Index];
		const UDANpcArchetype* Archetype = Npc.IsAlive() ? Archetypes.FindArchetype(Npc.ArchetypeId) : nullptr;
		if (!Archetype || Npc.HomeRegion.IsNone())
		{
			continue;
		}
		ArchetypeOf[Index] = Archetype;
		Cover[Index] = DANpcSharingPrivate::HungerCover(*Archetype, Npc);
		ByRegion.FindOrAdd(Npc.HomeRegion).Add(Index);
	}

	for (int32 TakerIndex = 0; TakerIndex < Records.Num(); ++TakerIndex)
	{
		const FDANpcRecord& Taker = Records[TakerIndex];
		const UDANpcArchetype* TakerArchetype = ArchetypeOf[TakerIndex];
		if (!TakerArchetype || Taker.Needs.Hunger >= TakerArchetype->Hunger.ActBelow || Cover[TakerIndex] > 0.0)
		{
			continue;
		}
		const TArray<int32>& Neighbours = ByRegion.FindChecked(Taker.HomeRegion);
		bool bFed = false;
		for (int32 Slot = 0; !bFed && Slot < Neighbours.Num(); ++Slot)
		{
			const int32 GiverIndex = Neighbours[Slot];
			const UDANpcArchetype* GiverArchetype = ArchetypeOf[GiverIndex];
			const double Spare = GiverArchetype ? Cover[GiverIndex] - DANpcSharingPrivate::OwnStock(*GiverArchetype) : 0.0;
			if (GiverIndex == TakerIndex || Spare <= 0.0)
			{
				continue;
			}
			const FDANpcRecord& Giver = Records[GiverIndex];
			for (const FDANpcConsumable& Food : TakerArchetype->Consumables)
			{
				const FName ItemId = Food.GetItemId();
				if (Food.Need != EDANeed::Hunger || Food.Restore <= 0.f || ItemId.IsNone() || Giver.Inventory.CountItem(ItemId) <= 0)
				{
					continue;
				}
				// The giver keeps its own stock: it gives a unit only if what is left still covers it.
				const float GiverRestore = DANpcSharingPrivate::RestoreOf(*GiverArchetype, ItemId);
				if (Spare < GiverRestore)
				{
					continue;
				}
				FDAInventory* From = Npcs.GetMutableInventory(Giver.Id);
				FDAInventory* To = Npcs.GetMutableInventory(Taker.Id);
				if (!From || !To || From->RemoveItem(ItemId, 1) != EDAInventoryResult::Success)
				{
					continue;
				}
				if (To->AddItem(Catalog, ItemId, 1) != EDAInventoryResult::Success)
				{
					// No room in the taker's pack: the unit goes back where it came from.
					From->AddItem(Catalog, ItemId, 1);
					continue;
				}
				Cover[GiverIndex] -= GiverRestore;
				Cover[TakerIndex] += Food.Restore;
				++Stats.UnitsShared;
				bFed = true;
				break;
			}
		}
		Stats.Unfed += bFed ? 0 : 1;
	}
	return Stats;
}
