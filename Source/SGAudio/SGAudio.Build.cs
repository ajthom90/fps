// Game audio: weapons, footsteps, ambience and the Shift. Client-only, like SGUI: it listens to
// gameplay (SGGameplay never depends on it), so the Server target never builds it.
using UnrealBuildTool;

public class SGAudio : ModuleRules
{
	public SGAudio(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "SGCore", "SGGameplay" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Json", "AssetRegistry", "AudioMixer" });
	}
}
