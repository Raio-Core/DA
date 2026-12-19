// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

/// In-game admin and debug suite: server-authoritative commands with permission roles.
/// Loaded by every target (server, client, game, editor) because commands run on the server and are typed on the client.
public class DAAdmin : ModuleRules
{
	public DAAdmin(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			// Public: UDAAdminSettings holds FKey fields (fly up/down keys).
			"InputCore",
			// Public: UDAAdminSettings derives from UDeveloperSettings.
			"DeveloperSettings",
			// Public: UDAAdminPanel is a UUserWidget.
			"UMG",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"GameplayAbilities",
			"GameplayTags",
			// Player state, wallet, inventory, item catalog, attribute set, State.Invulnerable tag.
			"DAGameplay",
			// Extras: NPC simulation and world time views and controls.
			"DASimulation",
			"Slate",
			"SlateCore",
		});

		// Developer cheats (god mode, free items and coin, speed) are compiled out of Shipping builds entirely.
		// Moderation and game-master commands stay in Shipping, locked behind server-side roles.
		bool bDevCheats = Target.Configuration != UnrealTargetConfiguration.Shipping;
		PublicDefinitions.Add("DA_WITH_DEV_CHEATS=" + (bDevCheats ? "1" : "0"));
	}
}
