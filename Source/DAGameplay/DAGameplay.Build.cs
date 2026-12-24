// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

public class DAGameplay : ModuleRules
{
	public DAGameplay(ReadOnlyTargetRules Target) : base(Target)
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
			// Public: DAInventoryComponent.h exposes an FFastArraySerializer.
			"NetCore",
			// Public: UDAPerformanceSettings derives from UDeveloperSettings. The other settings classes here stay private.
			"DeveloperSettings",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// World content JSON (Content/DarkAge/Data) read with FJsonObjectConverter.
			"Json",
			"JsonUtilities",
			// FUniqueNetIdWrapper::ToString (stable trader IDs) lives in CoreOnline.
			"CoreOnline",
			// Hit effects. Cascade particles moved out of Engine into this plugin module in 5.9.
			"Niagara",
			"CascadeRuntime",
		});
	}
}
