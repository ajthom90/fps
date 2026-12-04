// Primary game module: characters, weapons, modes.
// RULE: never depend on SGUI. UI depends on gameplay, not the reverse, so the
// Server target never pulls in client-only code.
using UnrealBuildTool;

public class SGGameplay : ModuleRules
{
	public SGGameplay(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "SGCore", "SGNet", "SGOnline" });
		PrivateDependencyModuleNames.AddRange(new string[] { "EngineSettings", "Json", "NavigationSystem", "RenderCore" });
	}
}
