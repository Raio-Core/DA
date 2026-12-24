// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Crafting/DACraftingSettings.h"
#include "Crafting/DACraftingTags.h"
#include "DAGameplay.h"

#define LOCTEXT_NAMESPACE "DACraftingSettings"

UDACraftingSettings::UDACraftingSettings()
{
	auto AddStation = [this](const FGameplayTag& Tag, const FText& Name, const FText& Description)
	{
		FDACraftingStationInfo& Info = Stations.AddDefaulted_GetRef();
		Info.StationTag = Tag;
		Info.DisplayName = Name;
		Info.Description = Description;
	};
	AddStation(DACraftingTags::Station_Forge, LOCTEXT("Forge", "Smith's Forge"), LOCTEXT("ForgeInfo", "Smelting, blades, tools, mail and plate."));
	AddStation(DACraftingTags::Station_Tannery, LOCTEXT("Tannery", "Tanner's Yard"), LOCTEXT("TanneryInfo", "Hides into leather."));
	AddStation(DACraftingTags::Station_Workbench, LOCTEXT("Workbench", "Carpenter's Workbench"), LOCTEXT("WorkbenchInfo", "Planks, bows, shields, spears and stitched leather."));
	AddStation(DACraftingTags::Station_Alchemy, LOCTEXT("Alchemy", "Alchemist's Table"), LOCTEXT("AlchemyInfo", "Poultices, salves and draughts."));
	AddStation(DACraftingTags::Station_Hearth, LOCTEXT("Hearth", "Hearth"), LOCTEXT("HearthInfo", "Roasting, baking and clean bandages."));
}

const FDAQualityEffects& UDACraftingSettings::ResolveQualityEffects() const
{
	check(IsInGameThread());
	if (QualityTable.IsNull())
	{
		return QualityEffects;
	}
	if (const UDAQualityEffectsTable* Table = QualityTable.Get())
	{
		return Table->Effects;
	}
	// Hits and prices ask for this all the time: a table that is missing is looked for once, not on every call.
	static FSoftObjectPath MissingTable;
	if (MissingTable == QualityTable.ToSoftObjectPath())
	{
		return QualityEffects;
	}
	UDAQualityEffectsTable* Loaded = QualityTable.LoadSynchronous();
	if (!Loaded)
	{
		MissingTable = QualityTable.ToSoftObjectPath();
		UE_LOG(LogDAGameplay, Warning, TEXT("Quality table %s can't be loaded; using Quality Effects from DarkAge Crafting instead"), *QualityTable.ToString());
		return QualityEffects;
	}
	if (!GIsEditor)
	{
		// Only this soft reference points at it, so garbage collection would unload it. The editor keeps its assets itself.
		Loaded->AddToRoot();
	}
	return Loaded->Effects;
}

#undef LOCTEXT_NAMESPACE
