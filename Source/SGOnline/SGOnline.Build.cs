// Platform-agnostic online/platform services interface.
using UnrealBuildTool;

public class SGOnline : ModuleRules
{
	public SGOnline(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "SGCore" });
		PrivateDependencyModuleNames.AddRange(new string[] {  });
	}
}
