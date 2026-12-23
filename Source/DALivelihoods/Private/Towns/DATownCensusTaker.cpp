// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DATownCensusTaker.h"
#include "DANpcArchetype.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulation.h"
#include "Farming/DAFarmSimulation.h"

TMap<FName, FDATownCensus> FDATownCensusTaker::CountAll(const FDANpcSimulation& Npcs, const FDANpcArchetypeSource& Archetypes, const FDAFarmSimulation* Farms,
	TFunctionRef<double(FName)> SinceSimSeconds, const FDATownRules& Rules)
{
	TMap<FName, FDATownCensus> Out;
	for (const FDANpcRecord& Npc : Npcs.GetNpcs())
	{
		if (Npc.HomeRegion.IsNone())
		{
			continue;
		}
		if (!Npc.IsAlive())
		{
			if (Npc.DeathSimTime > SinceSimSeconds(Npc.HomeRegion))
			{
				FDATownCensus& Bereaved = Out.FindOrAdd(Npc.HomeRegion);
				++Bereaved.Deaths;
				Bereaved.Killed += Npc.DeathCause == EDANpcDeathCause::Killed ? 1 : 0;
			}
			continue;
		}

		FDATownResident Resident;
		Resident.Role = DANpcArchetypePresets::GetRole(Npc.ArchetypeId);
		Resident.Coins = Npc.Coins;
		Resident.bStarving = Npc.Needs.Hunger <= 0.f && Npc.StarvingSeconds >= static_cast<double>(Rules.StarvingAfterSimHours) * 3600.0;
		FVector WorkSite;
		FName SiteKey;
		const bool bFarmedToday = Farms && Farms->GetRecentWorkSite(Npc.Id, Farms->GetSimTimeSeconds(), 24.0, WorkSite, SiteKey);
		Resident.bIdle = Npc.IsFreeForJobs() && !bFarmedToday; // Someone at the midday meal is not out of work.
		if (const UDANpcArchetype* Archetype = Archetypes.FindArchetype(Npc.ArchetypeId))
		{
			Resident.FoodPerDay = FMath::Max(0.f, Archetype->Hunger.DecayPerSimHour) * 24.0;
			for (const FDANpcConsumable& Food : Archetype->Consumables)
			{
				if (Food.Need == EDANeed::Hunger && Food.Restore > 0.f)
				{
					Resident.FoodHeld += static_cast<double>(Npc.Inventory.CountItem(Food.GetItemId())) * Food.Restore;
				}
			}
		}

		FDATownCensus& Town = Out.FindOrAdd(Npc.HomeRegion);
		Town.AddResident(Resident);
		for (const FName Material : Rules.MaterialItems)
		{
			if (const int32 Held = Npc.Inventory.CountItem(Material))
			{
				Town.Materials.FindOrAdd(Material) += Held;
			}
		}
	}
	if (Farms)
	{
		for (const FDAFarmPlot& Plot : Farms->GetPlots())
		{
			if (!Plot.Region.IsNone())
			{
				FDATownCensus& Town = Out.FindOrAdd(Plot.Region);
				++Town.Fields;
				Town.FieldsSown += Plot.State != EDACropState::Fallow ? 1 : 0;
			}
		}
		for (const FDAAnimalPen& Pen : Farms->GetPens())
		{
			if (!Pen.Region.IsNone())
			{
				Out.FindOrAdd(Pen.Region).Animals += Pen.Animals.Num();
			}
		}
	}
	return Out;
}
