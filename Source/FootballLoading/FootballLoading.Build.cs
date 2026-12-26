using UnrealBuildTool;

/** The loading screen. A module of its own, because the engine wants to show it before the game's module is loaded. */
public class FootballLoading : ModuleRules
{
	public FootballLoading(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Slate", "SlateCore" });
		PrivateDependencyModuleNames.AddRange(new string[] { "MoviePlayer", "Projects", "RHI" });
	}
}
