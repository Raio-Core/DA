// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

// Server-authoritative enemies: data-driven definitions, a brain with aggro and leash rules, telegraphed attacks that dodge
// i-frames can beat, region spawners and a boss with phases. Depends on DAGameplay for GAS, loot and the player state.
public class DAEncounters : ModuleRules
{
	public DAEncounters(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"NetCore",
			"DAGameplay",
			// Public: UDAWildlifeSettings derives from UDeveloperSettings.
			"DeveloperSettings",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// AAIController::MoveToLocation and the nav mesh.
			"AIModule",
			"NavigationSystem",
			// The world clock, for boss lockouts counted in in-game days.
			"DASimulation",
			// Creature looks (Content/DarkAge/Data/CreatureLooks.json) read with FJsonObjectConverter.
			"Json",
			"JsonUtilities",
		});
	}
}
