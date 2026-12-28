using System.IO;
using System.Text.RegularExpressions;
using UnrealBuildTool;

public class FootballGame : ModuleRules
{
	public FootballGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Many files keep helpers of the same name to themselves, which clash when files are compiled together.
		bUseUnity = false;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"DeveloperSettings",
			"Engine",
			"EnhancedInput",
			"InputCore",
			"OnlineSubsystem"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "ApplicationCore", "AudioMixer", "CoreOnline", "EOSSDK", "EOSShared", "FootballLoading", "HTTP", "MoviePlayer", "NetCore", "OnlineServicesInterface", "OnlineSubsystemUtils", "RenderCore", "Slate", "SlateCore", "Sockets" });

		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			// Asks whether the game may send notifications.
			PrivateDependencyModuleNames.Add("AndroidPermission");

			// Asks Google Play for a newer version.
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(ModuleDirectory, "Updates_UPL.xml"));
		}

		// Finds lobbies on the local network.
		DynamicallyLoadedModuleNames.Add("OnlineSubsystemNull");

		AddEpicKeys(Target);
	}

	/** The keys to Epic Online Services are kept out of the repo. Without the file they are empty, and the game does without. */
	private void AddEpicKeys(ReadOnlyTargetRules Target)
	{
		string KeysFile = Path.Combine(Target.ProjectFile.Directory.FullName, "Config", "EpicKeys.ini");
		string Text = File.Exists(KeysFile) ? File.ReadAllText(KeysFile) : "";
		ExternalDependencies.Add(KeysFile);
		foreach (string[] Key in new[] {
			new[] { "ProductId", "PRODUCT_ID" },
			new[] { "SandboxId", "SANDBOX_ID" },
			new[] { "DeploymentId", "DEPLOYMENT_ID" },
			new[] { "ClientId", "CLIENT_ID" },
			new[] { "ClientSecret", "CLIENT_SECRET" } })
		{
			Match Found = Regex.Match(Text, "^" + Key[0] + @"=([\w+/=.-]*)\s*$", RegexOptions.Multiline);
			PrivateDefinitions.Add("JF_EPIC_" + Key[1] + "=\"" + Found.Groups[1].Value + "\"");
		}
	}
}
