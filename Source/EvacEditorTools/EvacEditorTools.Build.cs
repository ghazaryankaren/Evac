using UnrealBuildTool;

/** Dumps the values of every asset to text, to compare two builds. Editor only. */
public class EvacEditorTools : ModuleRules
{
	public EvacEditorTools(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"UnrealEd",
			// Finding the game's own packages (EvacDumpCommandlet).
			"AssetRegistry"
		});
	}
}
