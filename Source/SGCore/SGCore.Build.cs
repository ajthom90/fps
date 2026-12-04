// Shared types, data schemas and helpers. No platform or online dependencies.
using UnrealBuildTool;

public class SGCore : ModuleRules
{
	public SGCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Json", "JsonUtilities", "RHI", "RenderCore" });
	}
}
