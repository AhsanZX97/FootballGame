using UnrealBuildTool;

public class FootballGameTarget : TargetRules
{
	public FootballGameTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.AddRange(new string[] { "FootballGame", "FootballLoading" });
	}
}
