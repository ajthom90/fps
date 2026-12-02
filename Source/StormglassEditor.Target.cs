using UnrealBuildTool;
using System.Collections.Generic;

public class StormglassEditorTarget : TargetRules
{
	public StormglassEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "SGCore", "SGNet", "SGOnline", "SGGameplay", "SGAI", "SGUI", "SGAudio" });
	}
}
