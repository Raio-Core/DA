// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Crafting/DACatalystAndSalvage.h"
#include "Dice/DADiceSubsystem.h"
#include "Math/RandomStream.h"

namespace DACatalystPrivate
{
	void DefaultsForSource(const EDACatalystSourceKind Kind, FName& OutId, FName& OutTrait)
	{
		switch (Kind)
		{
		case EDACatalystSourceKind::BeastTrophy:
			OutId = FName(TEXT("cat_dire_tendon"));
			OutTrait = FName(TEXT("Trait_KeenEdge"));
			return;
		case EDACatalystSourceKind::RootrotCore:
			OutId = FName(TEXT("cat_graft_heartwood"));
			OutTrait = FName(TEXT("Trait_Blightbane"));
			return;
		case EDACatalystSourceKind::OutlawSalvage:
			OutId = FName(TEXT("cat_tempered_scrap"));
			OutTrait = FName(TEXT("Trait_StoutRivets"));
			return;
		case EDACatalystSourceKind::BarrowRelicShard:
			OutId = FName(TEXT("cat_barrow_alloy"));
			OutTrait = FName(TEXT("Trait_AncientWard"));
			return;
		}
		OutId = FName(TEXT("cat_dire_tendon"));
		OutTrait = FName(TEXT("Trait_KeenEdge"));
	}
}

bool FDACatalystAndSalvageLogic::RollMonsterCatalystDrop(const EDACatalystSourceKind SourceKind,
	const int32 EnemyTier, const int32 HunterSkillMod, const FString& HunterName,
	FRandomStream& Stream, FDACraftCatalyst& OutCatalyst)
{
	const int32 SafeTier = FMath::Clamp(EnemyTier, 1, 5);
	const int32 DC = 10 + SafeTier;
	const FDADiceRollResult Roll = UDADiceSubsystem::RollD20(
		HunterSkillMod, DC, EDADiceRollMode::Normal, TEXT("HarvestCatalyst"), &Stream);

	if (!Roll.bSuccess)
	{
		OutCatalyst = FDACraftCatalyst{};
		return false;
	}

	OutCatalyst.SourceKind = SourceKind;
	DACatalystPrivate::DefaultsForSource(SourceKind, OutCatalyst.CatalystId, OutCatalyst.TraitTag);
	const int32 MarginBonus = FMath::Clamp((Roll.Total - DC) / 4, 0, 3);
	OutCatalyst.QualityBonus = FMath::Clamp(SafeTier + MarginBonus - (Roll.bCriticalSuccess ? 0 : 1), 1, 6);
	OutCatalyst.HarvestedBy = HunterName;
	return true;
}

FDASalvageYield FDACatalystAndSalvageLogic::SalvageBrokenGear(const FName RawMaterialId,
	const int32 BaseScrapCount, const int32 SmelterSkillMod, FRandomStream& Stream)
{
	FDASalvageYield Yield;
	if (RawMaterialId.IsNone() || BaseScrapCount <= 0)
	{
		return Yield;
	}

	const FDADiceRollResult Roll = UDADiceSubsystem::RollD20(
		SmelterSkillMod, 12, EDADiceRollMode::Normal, TEXT("SalvageGear"), &Stream);
	Yield.RawMaterialId = RawMaterialId;
	Yield.Quantity = Roll.bSuccess ? (BaseScrapCount + (Roll.bCriticalSuccess ? 2 : 1)) : FMath::Max(1, BaseScrapCount / 2);
	return Yield;
}

FDACatalystCraftOutcome FDACatalystAndSalvageLogic::CraftWithCatalyst(const int32 CrafterSkillMod,
	const FDACraftCatalyst& Catalyst, const int32 RecipeDC, const FString& CrafterName, FRandomStream& Stream)
{
	const int32 SafeDC = FMath::Max(1, RecipeDC);
	const int32 EffectiveMod = CrafterSkillMod + FMath::Clamp(Catalyst.QualityBonus, 0, 6);
	const FDADiceRollResult Roll = UDADiceSubsystem::RollD20(
		EffectiveMod, SafeDC, EDADiceRollMode::Normal, TEXT("CatalystCraft"), &Stream);

	FDACatalystCraftOutcome Outcome;
	Outcome.RollTotal = Roll.Total;
	Outcome.bMasterwork = Roll.bCriticalSuccess || Roll.Total >= SafeDC + 10;
	Outcome.AppliedTraitTag = Roll.bSuccess ? Catalyst.TraitTag : NAME_None;

	const FString SmithPart = CrafterName.IsEmpty() ? TEXT("Unknown Smith") : CrafterName;
	const FString HunterPart = Catalyst.HarvestedBy.IsEmpty() ? TEXT("Unknown Hunter") : Catalyst.HarvestedBy;
	Outcome.ProvenanceLabel = FString::Printf(TEXT("Forged by %s with trophy from %s"), *SmithPart, *HunterPart);
	return Outcome;
}
