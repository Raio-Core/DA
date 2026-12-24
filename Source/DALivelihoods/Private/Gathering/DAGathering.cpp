// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Gathering/DAGathering.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemTags.h"
#include "Items/DAItemTypes.h"

#define LOCTEXT_NAMESPACE "DAGathering"

namespace DAGatheringPrivate
{
	FDALootEntry Entry(const TCHAR* ItemId, int32 Min, int32 Max, int32 ChanceBasisPoints = 10000)
	{
		FDALootEntry Out;
		Out.Item = FDAItemAmount(FName(ItemId), Min);
		Out.MaxCount = Max;
		Out.ChanceBasisPoints = ChanceBasisPoints;
		return Out;
	}
}

FString FDAGatherNodeRules::Validate() const
{
	if (Yield.Entries.IsEmpty())
	{
		return TEXT("A gathering node must yield something.");
	}
	for (const FDALootEntry& Item : Yield.Entries)
	{
		if (Item.Item.GetItemId().IsNone() || Item.Item.Count < 1)
		{
			return TEXT("A yield entry has no item or a zero count.");
		}
	}
	if (Charges < 1)
	{
		return TEXT("Charges must be at least 1.");
	}
	return FString();
}

FDAGatherNodeRules FDAGatherLogic::MakePreset(EDAGatherNodeKind Kind)
{
	using DAGatheringPrivate::Entry;
	FDAGatherNodeRules R;
	switch (Kind)
	{
	case EDAGatherNodeKind::Tree:
		R.Verb = LOCTEXT("Fell", "Fell");
		R.NodeName = LOCTEXT("Tree", "tree");
		R.RequiredTool = DAItemTags::Item_Tool_Woodcutting;
		R.Yield.Entries = {Entry(TEXT("Item_Log"), 1, 2)};
		R.Charges = 6;
		R.RegrowWorldHours = 48.f;
		R.UseCooldownSeconds = 3.f;
		break;
	case EDAGatherNodeKind::Rock:
		R.Verb = LOCTEXT("Mine", "Mine");
		R.NodeName = LOCTEXT("Rock", "rock");
		R.RequiredTool = DAItemTags::Item_Tool_Mining;
		R.Yield.Entries = {Entry(TEXT("Item_Stone"), 1, 2), Entry(TEXT("Item_IronOre"), 1, 1, 2500)};
		R.Charges = 8;
		R.RegrowWorldHours = 24.f;
		R.UseCooldownSeconds = 3.f;
		break;
	case EDAGatherNodeKind::IronVein:
		R.Verb = LOCTEXT("Mine", "Mine");
		R.NodeName = LOCTEXT("IronVein", "iron vein");
		R.RequiredTool = DAItemTags::Item_Tool_Mining;
		R.Yield.Entries = {Entry(TEXT("Item_IronOre"), 1, 2)};
		R.Charges = 5;
		R.RegrowWorldHours = 72.f;
		R.UseCooldownSeconds = 3.5f;
		break;
	case EDAGatherNodeKind::HerbPatch:
		R.Verb = LOCTEXT("Pick", "Pick");
		R.NodeName = LOCTEXT("Herbs", "herbs");
		R.Yield.Entries = {Entry(TEXT("Item_Herbs"), 1, 3)};
		R.Charges = 3;
		R.RegrowWorldHours = 12.f;
		R.UseCooldownSeconds = 1.5f;
		break;
	case EDAGatherNodeKind::SaltDeposit:
		R.Verb = LOCTEXT("Mine", "Mine");
		R.NodeName = LOCTEXT("Salt", "salt deposit");
		R.RequiredTool = DAItemTags::Item_Tool_Mining;
		R.Yield.Entries = {Entry(TEXT("Item_Salt"), 1, 2)};
		R.Charges = 6;
		R.RegrowWorldHours = 48.f;
		R.UseCooldownSeconds = 3.f;
		break;
	case EDAGatherNodeKind::BlackOak:
		R.Verb = LOCTEXT("Fell", "Fell");
		R.NodeName = LOCTEXT("BlackOak", "black oak");
		R.RequiredTool = DAItemTags::Item_Tool_Woodcutting;
		R.RequiredSkill = TEXT("Skill_Woodcutting");
		R.RequiredSkillLevel = 25;
		R.Yield.Entries = {Entry(TEXT("Item_BlackOakLog"), 1, 2)};
		R.Charges = 8;
		R.RegrowWorldHours = 48.f;
		R.UseCooldownSeconds = 4.f;
		break;
	case EDAGatherNodeKind::BarrowYew:
		R.Verb = LOCTEXT("Fell", "Fell");
		R.NodeName = LOCTEXT("BarrowYew", "barrow yew");
		R.RequiredTool = DAItemTags::Item_Tool_Woodcutting;
		R.RequiredSkill = TEXT("Skill_Woodcutting");
		R.RequiredSkillLevel = 65;
		R.Yield.Entries = {Entry(TEXT("Item_BarrowYewLog"), 1, 1)};
		R.Charges = 8;
		R.RegrowWorldHours = 72.f;
		R.UseCooldownSeconds = 5.f;
		break;
	case EDAGatherNodeKind::DeepVein:
		R.Verb = LOCTEXT("Mine", "Mine");
		R.NodeName = LOCTEXT("DeepVein", "deep iron seam");
		R.RequiredTool = DAItemTags::Item_Tool_Mining;
		R.RequiredSkill = TEXT("Skill_Mining");
		R.RequiredSkillLevel = 45;
		R.Yield.Entries = {Entry(TEXT("Item_DeepOre"), 1, 2)};
		R.Charges = 8;
		R.RegrowWorldHours = 72.f;
		R.UseCooldownSeconds = 4.f;
		break;
	case EDAGatherNodeKind::PaleVein:
		R.Verb = LOCTEXT("Mine", "Mine");
		R.NodeName = LOCTEXT("PaleVein", "pale vein");
		R.RequiredTool = DAItemTags::Item_Tool_Mining;
		R.RequiredSkill = TEXT("Skill_Mining");
		R.RequiredSkillLevel = 75;
		R.Yield.Entries = {Entry(TEXT("Item_PaleOre"), 1, 1)};
		R.Charges = 8;
		R.RegrowWorldHours = 96.f;
		R.UseCooldownSeconds = 5.f;
		break;
	case EDAGatherNodeKind::MoonwortPatch:
		R.Verb = LOCTEXT("Pick", "Pick");
		R.NodeName = LOCTEXT("MoonwortPatch", "moonwort");
		R.RequiredSkill = TEXT("Skill_Herbalism");
		R.RequiredSkillLevel = 25;
		R.Yield.Entries = {Entry(TEXT("Item_Moonwort"), 1, 2)};
		R.Charges = 5;
		R.RegrowWorldHours = 24.f;
		R.UseCooldownSeconds = 2.5f;
		break;
	case EDAGatherNodeKind::MandrakePatch:
		R.Verb = LOCTEXT("Dig", "Dig");
		R.NodeName = LOCTEXT("MandrakePatch", "mandrake");
		R.RequiredSkill = TEXT("Skill_Herbalism");
		R.RequiredSkillLevel = 65;
		R.Yield.Entries = {Entry(TEXT("Item_Mandrake"), 1, 1)};
		R.Charges = 5;
		R.RegrowWorldHours = 48.f;
		R.UseCooldownSeconds = 4.f;
		break;
	case EDAGatherNodeKind::Custom:
	default:
		R.Verb = LOCTEXT("Gather", "Gather");
		R.NodeName = LOCTEXT("Node", "resources");
		break;
	}
	return R;
}

FDAGatherNodeState FDAGatherLogic::MakeFull(const FDAGatherNodeRules& Rules)
{
	FDAGatherNodeState State;
	State.ChargesLeft = FMath::Max(1, Rules.Charges);
	return State;
}

void FDAGatherLogic::Refresh(FDAGatherNodeState& State, const FDAGatherNodeRules& Rules, double NowHours)
{
	if (State.ChargesLeft <= 0 && NowHours >= State.RegrowAtHours)
	{
		State.ChargesLeft = FMath::Max(1, Rules.Charges);
	}
}

EDAGatherCheck FDAGatherLogic::Check(const FDAGatherNodeState& State, const FDAGatherNodeRules& Rules, bool bHasTool, double SecondsSinceLastUse, bool bSkilled,
	float ToolSpeed)
{
	if (State.ChargesLeft <= 0)
	{
		return EDAGatherCheck::Depleted;
	}
	if (!bHasTool)
	{
		return EDAGatherCheck::MissingTool;
	}
	if (!bSkilled)
	{
		return EDAGatherCheck::NotSkilled;
	}
	const float Speed = Rules.RequiredTool.IsValid() ? FMath::Max(ToolSpeed, UE_KINDA_SMALL_NUMBER) : 1.f;
	if (SecondsSinceLastUse < Rules.UseCooldownSeconds / Speed)
	{
		return EDAGatherCheck::TooSoon;
	}
	return EDAGatherCheck::Ok;
}

void FDAGatherLogic::Consume(FDAGatherNodeState& State, const FDAGatherNodeRules& Rules, double NowHours)
{
	if (State.ChargesLeft <= 0)
	{
		return;
	}
	--State.ChargesLeft;
	++State.Uses;
	if (State.ChargesLeft == 0)
	{
		State.RegrowAtHours = NowHours + Rules.RegrowWorldHours;
	}
}

bool FDAGatherLogic::HasTool(const FDAItemCatalog& Catalog, FName WieldedItem, const FGameplayTag& Required)
{
	if (!Required.IsValid())
	{
		return true;
	}
	const UDAItemDefinition* Def = WieldedItem.IsNone() ? nullptr : Catalog.FindItemDefinition(WieldedItem);
	return Def && Def->ItemTags.HasTag(Required);
}

#undef LOCTEXT_NAMESPACE
