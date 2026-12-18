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
			"DAGameplay",
		});

		// Read-only, for the minimap's dots: which pawns are enemies, animals or simulated NPCs.
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"DAEncounters",
			"DASimulation",
		});
	}
}
