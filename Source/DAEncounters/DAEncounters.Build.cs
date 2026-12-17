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
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// AAIController::MoveToLocation and the nav mesh.
			"AIModule",
			"NavigationSystem",
		});
	}
}
