// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

public class DAAdmin : ModuleRules
{
	public DAAdmin(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// The whole admin and debug suite is compiled out of Shipping builds. Classes still exist (UHT needs them)
		// but nothing is created, registered or callable: see DAAdmin.h.
		PublicDefinitions.Add(Target.Configuration == UnrealTargetConfiguration.Shipping ? "WITH_DA_ADMIN=0" : "WITH_DA_ADMIN=1");

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"NetCore",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"DeveloperSettings",
			"UMG",
			"Slate",
			"SlateCore",
			"InputCore",
			"DAGameplay",
			"DASimulation",
		});
	}
}
