using UnrealBuildTool;

/**
 * Debug commands, automated test runs and watches for the game. The game never references this module, and Evac.uproject keeps it
 * out of Shipping, so none of it reaches a shipped build.
 */
[SupportedConfigurations(UnrealTargetConfiguration.Debug, UnrealTargetConfiguration.DebugGame, UnrealTargetConfiguration.Development,
	UnrealTargetConfiguration.Test)]
public class EvacDebug : ModuleRules
{
	public EvacDebug(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// If a module references this one in Shipping, the build fails instead of giving a warning.
		CppCompileWarningSettings.ModuleUnsupportedWarningLevel = WarningLevel.Error;

		PrivateDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"AIModule",
			"ApplicationCore",
			"InputCore",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayTags",
			"Slate",
			"SlateCore",
			"UMG",
			"CommonInput",
			"CommonUI"
		});

		// The game's own headers, from its Internal folder.
		PrivateDependencyModuleNames.Add("Evac");
	}
}
