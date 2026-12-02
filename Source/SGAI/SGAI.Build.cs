// Bots and campaign enemies: controllers, senses, cover, navigation use (docs/BOTS.md,
// docs/CAMPAIGN.md 7.2). Sits above SGGameplay. Built into every target that can be a server (the
// dedicated server, the Game target and the editor), not into the connect-only Client target:
// the module is "ServerOnly" in Stormglass.uproject.
// RULE: gameplay never depends on this module. Game modes ask for bots through ISGBotProvider.
using UnrealBuildTool;

public class SGAI : ModuleRules
{
	public SGAI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "AIModule", "GameplayTasks", "SGCore", "SGNet", "SGGameplay" });
		PrivateDependencyModuleNames.AddRange(new string[] { "NavigationSystem", "Json" });
	}
}
