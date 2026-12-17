// Copyright Raioix & Raiocore. All Rights Reserved 2026.

using UnrealBuildTool;
using System.Collections.Generic;

// Note: Client targets need a source-built engine; the launcher (installed)
// engine only builds Game and Editor targets.
public class DAClientTarget : TargetRules
{
	public DAClientTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Client;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.AddRange(new string[] { "DA", "DACharacters", "DAGameplay" });
	}
}
