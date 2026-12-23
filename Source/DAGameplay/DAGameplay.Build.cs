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
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// World content JSON (Content/DarkAge/Data) read with FJsonObjectConverter.
			"Json",
			"JsonUtilities",
			// UDAPersistenceSettings (Project Settings > Game > DarkAge Persistence).
			"DeveloperSettings",
			// FUniqueNetIdWrapper::ToString (stable trader IDs) lives in CoreOnline.
			"CoreOnline",
			// Hit effects. Cascade particles moved out of Engine into this plugin module in 5.9.
			"Niagara",
			"CascadeRuntime",
		});
	}
}
