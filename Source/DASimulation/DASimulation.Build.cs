// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

// Server-side living-world simulation: actor-free NPC records, needs, decisions and production.
// Depends on DAGameplay only for the shared item, recipe and inventory types. No GAS, no characters.
public class DASimulation : ModuleRules
{
	public DASimulation(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			// Public: NPC records hold an FDAInventory and archetypes reference FDAItemAmount.
			"DAGameplay",
			// Public: DASimulationSettings.h derives from UDeveloperSettings.
			"DeveloperSettings",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// World content JSON (Content/DarkAge/Data) read with FJsonObjectConverter.
			"Json",
			"JsonUtilities",
		});
	}
}
