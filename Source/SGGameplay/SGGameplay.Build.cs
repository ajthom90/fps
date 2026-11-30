// Primary game module: characters, weapons, modes.
using UnrealBuildTool;

public class SGGameplay : ModuleRules
{
	public SGGameplay(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "SGCore", "SGNet", "SGOnline" });
		PrivateDependencyModuleNames.AddRange(new string[] {  });
	}
}
