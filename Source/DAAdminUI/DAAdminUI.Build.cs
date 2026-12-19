// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

/// The staff admin panel (F10) and the client side of the debug overlays. Client-only: the dedicated server never loads it.
/// Every button sends a "da" command line through UDAAdminComponent, so the server still decides everything.
public class DAAdminUI : ModuleRules
{
	public DAAdminUI(ReadOnlyTargetRules Target) : base(Target)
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
			"DAAdmin",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// Enemy IDs for the spawn picker (pure code lists, safe on a client).
			"DAEncounters",
			// Faction IDs for the standing buttons.
			"DASimulation",
		});
	}
}
