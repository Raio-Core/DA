// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

// Building: the one record of every structure in the world, whoever owns it (NPC household, town, guild or player), with
// its rules, saving and looks. Depends on DAGameplay only, so towns, housing and sieges can all sit on top of it.
public class DABuilding : ModuleRules
{
	public DABuilding(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"NetCore",
			// Public: UDAStructureSettings derives from UDeveloperSettings.
			"DeveloperSettings",
			"DAGameplay",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// Player building: is the builder alive (ability tags), and telling the ground from what stands on it.
			"GameplayAbilities",
			"GameplayTags",
			"Landscape",
		});
	}
}
