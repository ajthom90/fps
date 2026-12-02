using UnrealBuildTool;
using System.Collections.Generic;

public class StormglassTarget : TargetRules
{
	public StormglassTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "SGCore", "SGNet", "SGOnline", "SGGameplay", "SGAI", "SGUI", "SGAudio" });
	}
}
