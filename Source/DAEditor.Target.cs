// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;
using System.Collections.Generic;

public class DAEditorTarget : TargetRules
{
	public DAEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("DA");
		RegisterModulesCreatedByRider();
	}

	private void RegisterModulesCreatedByRider()
	{
		ExtraModuleNames.AddRange(new string[] { "DACharacters", "DAGameplay", "DASimulation", "DAEncounters", "DAQuests", "DABuilding", "DALivelihoods", "DAExploration", "DAAdmin", "DAAdminUI", "DAUI", "DAAudio" });
	}
}

