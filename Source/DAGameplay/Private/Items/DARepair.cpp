// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DARepair.h"
#include "Combat/DACombatSettings.h"
#include "Crafting/DACraftingTags.h"
#include "Crafting/DAQualityEffects.h"
#include "Items/DADurability.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemProvenance.h"
#include "Items/DARecipeDefinition.h"

FDARepairTuning::FDARepairTuning()
	: Station(DACraftingTags::Station_Forge)
{
}

const FDARepairTuning& FDARepairTuning::Get()
{
	return GetDefault<UDACombatSettings>()->Repair;
}

float FDARepairRules::SkillMultiplier(int32 SkillLevel, int32 MasteryLevel, float Untrained, float AtMastery)
{
	// Clamped: skill levels may have no upper limit, and a repair must never cost or take less than nothing.
	const float Alpha = FMath::Clamp(static_cast<float>(SkillLevel - 1) / static_cast<float>(FMath::Max(1, MasteryLevel - 1)), 0.f, 1.f);
	return FMath::Max(0.f, FMath::Lerp(Untrained, AtMastery, Alpha));
}

EDARepairResult FDARepairRules::Quote(const FDAItemCatalog& Catalog, FName ItemId, int32 Wear, int32 SkillLevel, const FDARepairTuning& Tuning, FDARepairQuote& Out,
	const FDAItemProvenance* Mark)
{
	Out = FDARepairQuote();
	if (!Tuning.bEnabled)
	{
		return EDARepairResult::Disabled;
	}
	const UDAItemDefinition* Def = ItemId.IsNone() ? nullptr : Catalog.FindItemDefinition(ItemId);
	const int32 MaxDurability = !Def ? 0 : Mark ? FDAQualityEffects::Get().MaxDurability(Def->MaxDurability, *Mark) : Def->MaxDurability;
	if (MaxDurability <= 0 || Wear <= 0)
	{
		return EDARepairResult::NothingToRepair;
	}

	// What a repair from broken to new takes before skill, as fractions of units.
	TArray<TPair<FName, float>> FullCost;
	auto AddCost = [&FullCost, ItemId](FName MaterialId, float Count)
	{
		if (MaterialId.IsNone() || MaterialId == ItemId || Count <= 0.f)
		{
			return;
		}
		if (TPair<FName, float>* Existing = FullCost.FindByPredicate([MaterialId](const TPair<FName, float>& Entry) { return Entry.Key == MaterialId; }))
		{
			Existing->Value += Count;
			return;
		}
		FullCost.Emplace(MaterialId, Count);
	};
	if (!Def->RepairMaterials.IsEmpty())
	{
		for (const FDAItemAmount& Material : Def->RepairMaterials)
		{
			AddCost(Material.GetItemId(), static_cast<float>(Material.Count));
		}
	}
	else if (const UDARecipeDefinition* Recipe = Catalog.FindRecipeProducing(ItemId))
	{
		int32 Made = 0;
		for (const FDAItemAmount& Output : Recipe->Outputs)
		{
			Made += Output.GetItemId() == ItemId ? Output.Count : 0;
		}
		for (const FDAItemAmount& Input : Recipe->Inputs)
		{
			AddCost(Input.GetItemId(), static_cast<float>(Input.Count) / static_cast<float>(FMath::Max(1, Made)) * FMath::Max(0.f, Tuning.MaterialShare));
		}
		if (FullCost.IsEmpty() && Tuning.MaterialShare > 0.f)
		{
			return EDARepairResult::NotRepairable;
		}
	}
	else
	{
		return EDARepairResult::NotRepairable;
	}

	Out.Points = MaxDurability - FDADurabilityRules::Remaining(Wear, MaxDurability);
	const float Lost = static_cast<float>(Out.Points) / static_cast<float>(MaxDurability);
	const float MaterialScale = Lost * SkillMultiplier(SkillLevel, Tuning.MasteryLevel, Tuning.MaterialsUntrained, Tuning.MaterialsAtMastery);
	int32 MainMaterial = INDEX_NONE;
	for (int32 Index = 0; Index < FullCost.Num(); ++Index)
	{
		if (MainMaterial == INDEX_NONE || FullCost[Index].Value > FullCost[MainMaterial].Value)
		{
			MainMaterial = Index;
		}
	}
	for (int32 Index = 0; Index < FullCost.Num(); ++Index)
	{
		const int32 AtLeast = Tuning.bAlwaysCostsSomething && Index == MainMaterial ? 1 : 0;
		const int32 Count = FMath::Max(AtLeast, FMath::RoundToInt32(FullCost[Index].Value * MaterialScale));
		if (Count > 0)
		{
			Out.Materials.Emplace(FullCost[Index].Key, Count);
		}
	}

	Out.BaseSeconds = FMath::Max(0.f, Tuning.BaseSeconds) + Out.Points * FMath::Max(0.f, Tuning.SecondsPerPoint);
	Out.Seconds = Out.BaseSeconds * SkillMultiplier(SkillLevel, Tuning.MasteryLevel, Tuning.TimeUntrained, Tuning.TimeAtMastery);
	return EDARepairResult::Success;
}
