// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;

/// What a player hears around them: ambience by place, time of day, season and weather, and music by mood.
/// Client-only: the dedicated server never loads it. It only reads the world; nothing here changes gameplay.
public class DAAudio : ModuleRules
{
	public DAAudio(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			// Public: UDAAudioSettings derives from UDeveloperSettings.
			"DeveloperSettings",
			// Public: seasons in the sound rules.
			"DASimulation",
			// Public: weapon kinds, armour classes and impact materials in the settings.
			"DAGameplay",
			// Public: physical surfaces in the settings.
			"PhysicsCore",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// The sound library (Content/DarkAge/Data/Audio.json) read with FJsonObjectConverter.
			"Json",
			"JsonUtilities",
			// The sky driver, for which region's weather is on screen.
			"DA",
			// Enemy telegraphs and bosses, for combat music.
			"DAEncounters",
			// ADAEnemyCharacter's ability system interfaces.
			"GameplayAbilities",
			"GameplayTags",
			// Players: death, stamina.
			"DACharacters",
			// Settlements.
			"DALivelihoods",
		});
	}
}
