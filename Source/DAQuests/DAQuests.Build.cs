// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

// Server-authoritative quests generated from the living NPC simulation (real needs, grievances and rumours), their
// server-checked completion and wallet rewards, and templated dialogue built from NPC state and memories.
// Never calls an LLM: every line is a fixed template filled from simulation data.
public class DAQuests : ModuleRules
{
	public DAQuests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"NetCore",
			"DAGameplay",
			"DASimulation",
			// Kill events for hunt quests.
			"DAEncounters",
			// UDAQuestSettings derives from UDeveloperSettings and is Public so the UI can read the rules.
			"DeveloperSettings",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Json",
			"JsonUtilities",
		});
	}
}
