// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

// Livelihoods: the ways to live in the Sundered Reach besides fighting monsters. Meat that spoils on world time,
// gathering nodes, settlements of working NPCs, hirelings on contract, and faction battles a player can join.
// Server-authoritative throughout; Blueprints tune numbers and supply meshes only.
public class DALivelihoods : ModuleRules
{
	public DALivelihoods(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayAbilities",
			"GameplayTags",
			"NetCore",
			// Public: UDALivelihoodSettings derives from UDeveloperSettings.
			"DeveloperSettings",
			"DAGameplay",
			"DASimulation",
			// Towns ask for the buildings they put up through UDAStructureSubsystem; their settings hold building templates.
			"DABuilding",
			// Loot tables for gathering yields; enemy actors for battle soldiers.
			"DAEncounters",
			// The job board shows work orders through the quest board.
			"DAQuests",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AIModule",
			"Json",
		});
	}
}
