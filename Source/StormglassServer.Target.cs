using UnrealBuildTool;
using System.Collections.Generic;

public class StormglassServerTarget : TargetRules
{
	public StormglassServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "SGCore", "SGNet", "SGOnline", "SGGameplay", "SGAI" });
	}
}
