using UnrealBuildTool;
using System.Collections.Generic;

public class StormglassClientTarget : TargetRules
{
	public StormglassClientTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Client;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "SGCore", "SGNet", "SGOnline", "SGGameplay", "SGUI", "SGAudio" });
	}
}
