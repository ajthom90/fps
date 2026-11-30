// Netcode helpers: lag compensation history, replication policies.
using UnrealBuildTool;

public class SGNet : ModuleRules
{
	public SGNet(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "NetCore", "SGCore" });
		PrivateDependencyModuleNames.AddRange(new string[] {  });
	}
}
