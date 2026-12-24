// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Crafting/DACraftingTags.h"

namespace DACraftingTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Station, "Station", "Parent of every crafting station kind; recipes tagged with a child need that station");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Station_Workbench, "Station.Workbench", "Sawing, fletching, bows, spears, staves, leatherwork");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Station_Forge, "Station.Forge", "Smelting and smithing: ingots, blades, tools, mail and plate");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Station_Tannery, "Station.Tannery", "Turning hides into leather");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Station_Hearth, "Station.Hearth", "Cooking: a campfire or a kitchen hearth");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Station_Alchemy, "Station.Alchemy", "Poultices, salves and draughts");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Station_Workbench_Prison, "Station.Workbench.Prison", "The prison workshop: shivs, loaded dice; only prisoners may use its own recipes");
}
