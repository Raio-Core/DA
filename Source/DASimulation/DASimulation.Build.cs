// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

// Server-side living-world simulation: actor-free NPC records, needs, decisions and production.
// Depends on DAGameplay for the shared item, recipe and inventory types. The simulation itself uses no GAS and no actors;
// only the stand-in bodies in SimulationNpc/ do.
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
			// Public: ADASimulationNpc (the stand-in body) is an IAbilitySystemInterface.
			"GameplayAbilities",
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
			// NPC bodies walk on errands with a plain AAIController and path following.
			"AIModule",
		});
	}
}
