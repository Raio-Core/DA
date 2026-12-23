// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

// Exploration: places to find in the open world, what is written and buried there, riddles that lead from one to the
// next, and collections. Server-authoritative; the places themselves are data (Content/DarkAge/Data/Discoveries.json).
public class DAExploration : ModuleRules
{
	public DAExploration(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			// Public: UDAExplorationSettings derives from UDeveloperSettings.
			"DeveloperSettings",
			"NetCore",
			"DAGameplay",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"GameplayAbilities",
			"GameplayTags",
			"Json",
			"JsonUtilities",
			// Markers stand on the terrain, not on whatever roof or tree is above it.
			"Landscape",
		});
	}
}
