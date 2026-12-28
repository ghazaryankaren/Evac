using UnrealBuildTool;

public class Evac : ModuleRules
{
	public Evac(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Used by the headers in Internal, so a module that includes them gets these too.
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"AIModule",
			"ChaosVehicles",
			"CommonUI",
			"FieldNotification",
			"GameplayAbilities",
			"GameplayTags",
			"InputCore",
			"ModelViewViewModel",
			// Sessions for the menus: LAN games and joining (OnlineSubsystemNull).
			"OnlineSubsystem",
			"SlateCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"EnhancedInput",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"GameplayTasks",
			"AnimGraphRuntime",
			"AnimationLocomotionLibraryRuntime",
			"Niagara",
			"PhysicsControl",
			"PhysicsCore",
			"MotionWarping",
			"PoseSearch",
			"GeometryCollectionEngine",
			"CommonInput",
			"DeveloperSettings",
			"MoviePlayer",
			// The loading screen waits until the pipeline states are compiled (FShaderPipelineCache).
			"RenderCore",
			"OnlineSubsystemUtils",
			// The pellets of a shot travel as packed vectors (EvacGameplayCueNotify_Shot).
			"NetCore"
		});

		if (Target.bBuildEditor)
		{
			// The network tests (Private/Tests/Network): a listen server and a client in one play session in the editor, run by
			// CQTest. Editor modules only, so the game's own targets never see them.
			PrivateDependencyModuleNames.AddRange(new string[] {
				"CQTest",
				// The engine's network component includes the headers of Iris.
				"IrisCore",
				"LevelEditor",
				"UnrealEd"
			});
		}
	}
}
