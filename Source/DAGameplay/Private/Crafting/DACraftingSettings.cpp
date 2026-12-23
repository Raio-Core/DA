// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Crafting/DACraftingSettings.h"
#include "Crafting/DACraftingTags.h"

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

#undef LOCTEXT_NAMESPACE
