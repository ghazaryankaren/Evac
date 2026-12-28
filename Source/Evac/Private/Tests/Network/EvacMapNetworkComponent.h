#pragma once

#if WITH_EDITOR

#include "Components/PIENetworkComponent.h"

#if ENABLE_PIE_NETWORK_TEST

#include "Editor/UnrealEdEngine.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "LevelEditor.h"
#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"
#include "NavigationSystem.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealEdGlobals.h"

/**
 * The engine's network component always plays a new empty map, by default with a dedicated server and AGameModeBase. This one
 * plays one of the game's maps as a listen server, with the game mode that the map and the project choose. Network emulation
 * comes only from the test, because a new ULevelEditorPlaySettings copies the editor preferences of the machine it runs on.
 *
 * The play session replaces the map open in the editor without asking, so these tests run in a separate process. They refuse to
 * start over a map with unsaved changes.
 *
 * The setup repeats the steps of the base constructor (FBasePIENetworkComponent) with its own map and play session. Compare the
 * two after an engine upgrade.
 */
class FEvacMapNetworkComponent final : public FPIENetworkComponent<FBasePIENetworkComponentState>
{
public:
	/** What a step receives: the world of the machine it runs on and, on the server, the clients' connections. */
	using FState = FBasePIENetworkComponentState;

	/** Timeout for a step that waits for the network, real time, s. Longer than any answer takes, far shorter than the test. */
	static constexpr double StepSeconds = 15.0;

	FEvacMapNetworkComponent(FAutomationTestBase* InTestRunner, FTestCommandBuilder& InCommandBuilder, const bool bInInitializing)
		// Pass true to the base, which would otherwise queue its own setup on an empty map.
		: FPIENetworkComponent(InTestRunner, InCommandBuilder, /*IsInitializing=*/ true)
	{
		if (bInInitializing)
		{
			return;
		}
		QueueSetup();
		QueueTearDown();
	}

	/**
	 * Sets up what Evac's network tests play: a listen server and one guest on that map, with the same network emulation on both
	 * machines. Call it in BEFORE_EACH instead of using the engine's builder.
	 */
	void BuildWithGuest(const TCHAR* InMapPackage, const FPacketSimulationSettings& InEmulation)
	{
		MapPackage = InMapPackage;
		Emulation = InEmulation;
		FNetworkComponentBuilder<FState>()
			.WithClients(1)
			.AsListenServer()
			.WithPacketSimulationSettings(&Emulation)
			.Build(*this);
	}

	FEvacMapNetworkComponent& ThenServer(const TCHAR* Description, TFunction<void(FState&)> Action)
	{
		FPIENetworkComponent::ThenServer(Description, MoveTemp(Action));
		return *this;
	}

	FEvacMapNetworkComponent& ThenGuest(const TCHAR* Description, TFunction<void(FState&)> Action)
	{
		FPIENetworkComponent::ThenClient(Description, OnlyGuest, MoveTemp(Action));
		return *this;
	}

	FEvacMapNetworkComponent& UntilServer(const TCHAR* Description, TFunction<bool(FState&)> Query, const double Seconds = StepSeconds)
	{
		FPIENetworkComponent::UntilServer(Description, MoveTemp(Query), FTimespan::FromSeconds(Seconds));
		return *this;
	}

	FEvacMapNetworkComponent& UntilGuest(const TCHAR* Description, TFunction<bool(FState&)> Query, const double Seconds = StepSeconds)
	{
		FPIENetworkComponent::UntilClient(Description, OnlyGuest, MoveTemp(Query), FTimespan::FromSeconds(Seconds));
		return *this;
	}

private:
	/** The steps run later. The component lives as long as the test, so capturing "this" is safe. */
	void QueueSetup()
	{
		const FTimespan Timeout = FTimespan::FromSeconds(SetupTimeoutSeconds);
		CommandBuilder
			->Do(TEXT("Stop PIE"), [this]()
			{
				// After an error the remaining steps do not run, but the teardown does.
				if (CheckEditorMapIsSaved())
				{
					StopPie();
				}
			})
			.Then(TEXT("Load the map"), [this]()
			{
				LoadTestMap();
			})
			// Same as the engine's own map loading for tests: the bot and the enemies walk on the navmesh.
			.Until(TEXT("Wait for the navigation"), []()
			{
				return IsEditorNavigationReady();
			}, Timeout)
			.Then(TEXT("Start PIE"), [this]()
			{
				StartListenServer();
			})
			.Until(TEXT("Set the worlds"), [this]()
			{
				return SetWorlds();
			}, Timeout)
			.Then(TEXT("Set the packet settings"), [this]()
			{
				SetPacketSettings();
			})
			.Then(TEXT("Connect the clients to the server"), [this]()
			{
				ConnectClientsToServer();
			})
			.Until(TEXT("Wait for the clients"), [this]()
			{
				return AwaitClientsReady();
			}, Timeout);
	}

	/** Teardown steps run last in, first out. */
	void QueueTearDown()
	{
		CommandBuilder->OnTearDown(TEXT("Restore the editor"), [this]()
		{
			RestoreEditor();
		});
		CommandBuilder->OnTearDown(TEXT("End PIE"), [this]()
		{
			if (bMapReplaced)
			{
				GUnrealEd->RequestEndPlayMap();
			}
		});
	}

	/**
	 * Reports an error and returns false if the open map has unsaved changes, in the map itself or in its external actors,
	 * because the test would discard them.
	 */
	bool CheckEditorMapIsSaved() const
	{
		TArray<UPackage*> Unsaved;
		FEditorFileUtils::GetDirtyWorldPackages(Unsaved);
		if (Unsaved.IsEmpty())
		{
			return true;
		}
		TestRunner->AddError(FString::Printf(TEXT("%s has unsaved changes, and this test replaces the map open in the editor. ")
			TEXT("Save it, or run the test in a process of its own."), *GetNameSafe(Unsaved[0])));
		return false;
	}

	/**
	 * When the editor cannot load a map, it silently opens an empty one, and the test would fail for the wrong reason. Reports an
	 * error in that case.
	 */
	void LoadTestMap()
	{
		bMapReplaced = true;
		FAutomationEditorCommonUtils::LoadMap(MapPackage);
		const UWorld* Loaded = GUnrealEd->GetEditorWorldContext().World();
		if (!IsValid(Loaded) || Loaded->GetPackage()->GetName() != MapPackage)
		{
			TestRunner->AddError(FString::Printf(TEXT("The map %s did not load"), *MapPackage));
		}
	}

	/**
	 * When the test was built, the engine's restorer cleared the game mode of the map then open in the editor, and it restores it
	 * into whatever map is open now. After a test the open map is the test's, so an empty one replaces it first. A map that the
	 * test refused to replace is still open and gets its own game mode back.
	 */
	void RestoreEditor()
	{
		if (bMapReplaced)
		{
			// The request ends the play session at the end of the editor's tick. A session that is still running is ended now.
			if (IsValid(GUnrealEd->PlayWorld))
			{
				GUnrealEd->EndPlayMap();
			}
			FAutomationEditorCommonUtils::CreateNewMap();
		}
		StateRestorer.Restore();
	}

	void StartListenServer()
	{
		ULevelEditorPlaySettings* PlaySettings = NewObject<ULevelEditorPlaySettings>();
		PlaySettings->SetPlayNetMode(EPlayNetMode::PIE_ListenServer);
		// The listen server counts as a client.
		PlaySettings->SetPlayNumberOfClients(ServerState->ClientCount + 1);
		PlaySettings->bLaunchSeparateServer = false;
		PlaySettings->GameGetsMouseControl = false;
		PlaySettings->SetRunUnderOneProcess(true);
		PlaySettings->NetworkEmulationSettings.bIsNetworkEmulationEnabled = false;
		PlaySettings->ServerFixedFPS = 0;
		PlaySettings->ClientFixedFPS.Empty();

		FLevelEditorModule& LevelEditor = FModuleManager::Get().GetModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));
		FRequestPlaySessionParams SessionParams;
		SessionParams.WorldType = EPlaySessionWorldType::PlayInEditor;
		SessionParams.DestinationSlateViewport = LevelEditor.GetFirstActiveViewport();
		SessionParams.EditorPlaySettings = PlaySettings;
		// No game mode override: the map and the project choose it, as in a normal play session.
		GUnrealEd->RequestPlaySession(SessionParams);
		GUnrealEd->StartQueuedPlaySessionRequest();
	}

	static bool IsEditorNavigationReady()
	{
		UWorld* EditorWorld = GUnrealEd->GetEditorWorldContext().World();
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(EditorWorld);
		if (!IsValid(Navigation))
		{
			return true;
		}
		return !Navigation->IsNavigationBuildInProgress() && !Navigation->HasDirtyAreasQueued();
	}

	/** Guests are counted from 0. The host is not one of them. */
	static constexpr int32 OnlyGuest = 0;

	/** In a freshly started editor the game's maps take longer to load than the engine's network default of 30 s. */
	static constexpr double SetupTimeoutSeconds = 120.0;

	FString MapPackage;

	/** Whether the test's map has replaced the one that was open in the editor. */
	bool bMapReplaced = false;

	/** The base keeps a pointer to it and reads it once the connection is up. */
	FPacketSimulationSettings Emulation;
};

#endif // ENABLE_PIE_NETWORK_TEST

#endif // WITH_EDITOR
