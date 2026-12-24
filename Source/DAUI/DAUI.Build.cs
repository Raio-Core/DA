// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

/// Player-facing screens (inventory, equipment, market, bounties). Client-only: the dedicated server never loads it.
public class DAUI : ModuleRules
{
	public DAUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"Slate",
			"SlateCore",
			"UMG",
			"GameplayTags",
			"GameplayAbilities",
			"DeveloperSettings",
			"Json",
			"DAGameplay",
			"DABuilding",
			"DASimulation",
			"DAQuests",
			"DALivelihoods",
			"DAExploration",
			// The volume sliders set DAAudio's volumes.
			"DAAudio",
			"EnhancedInput",
		});

		// Graphics card name and memory, for picking a preset.
		PrivateDependencyModuleNames.Add("RHI");
		if (Target.Platform.IsInGroup(UnrealPlatformGroup.Windows))
		{
			// Lists the graphics cards on the settings screen.
			PublicSystemLibraries.Add("dxgi.lib");
		}
	}
}
