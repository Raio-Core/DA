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
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// FUniqueNetIdWrapper::ToString (player IDs) lives in CoreOnline.
			"CoreOnline",
			"GameplayAbilities",
			"GameplayTags",
			// Player state, wallet, inventory, item catalog, attribute set, State.Invulnerable tag.
			"DAGameplay",
			// World clock, weather and the NPC simulation ("da time", "da weather", "da sim").
			"DASimulation",
			// Enemies and animals, quest boards, faction standing ("da spawn", "da quests", "da standing").
			"DAEncounters",
			"DAQuests",
			"DALivelihoods",
			// "da discoveries", "da discover", "da gotosite".
			"DAExploration",
			// Bookmarks, test states and placed props are saved as JSON under Saved/DAAdmin on the server.
			"Json",
			"JsonUtilities",
		});

		// Developer cheats (god mode, free items and coin, speed) are compiled out of Shipping builds entirely.
		// Moderation and game-master commands stay in Shipping, locked behind server-side roles.
		bool bDevCheats = Target.Configuration != UnrealTargetConfiguration.Shipping;
		PublicDefinitions.Add("DA_WITH_DEV_CHEATS=" + (bDevCheats ? "1" : "0"));
	}
}
