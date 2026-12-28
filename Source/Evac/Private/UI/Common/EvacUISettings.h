#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Evac.h"
#include "EvacUISettings.generated.h"

class UClass;
class UEvacHUDWidget;
class UEvacInteractionPromptWidget;
class UEvacInventoryScreenWidget;
class UEvacJoinScreenWidget;
class UEvacLeanHintWidget;
class UEvacLobbyScreenWidget;
class UEvacMainMenuScreenWidget;
class UEvacPauseScreenWidget;
class UEvacQuitScreenWidget;
class UEvacResultsWidget;
class UEvacSettingsScreenWidget;

/** The widget blueprints the game uses. No map refers to them, so their folder has to be in the list of directories to always cook. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Evac UI"))
class UEvacUISettings final : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/**
	 * Returns the widget class. If none is set or it is not in memory, logs an error and returns null, and nothing opens.
	 * UEvacPreloadSubsystem loads every class named here when the game starts, and the first screens wait for it with
	 * CallWhenLoaded.
	 */
	template <typename T>
	static TSubclassOf<T> Resolve(const TSoftClassPtr<T>& Designed)
	{
		if (UClass* Loaded = Designed.Get())
		{
			return Loaded;
		}
		UE_LOG(LogEvac, Error, TEXT("Evac UI settings: the %s class '%s' is not set or not loaded, the widget does not open"),
			*T::StaticClass()->GetName(), *Designed.ToString());
		return nullptr;
	}

	UPROPERTY(Config, EditAnywhere, Category = "Menu")
	TSoftClassPtr<UEvacMainMenuScreenWidget> MainMenuScreen;

	UPROPERTY(Config, EditAnywhere, Category = "Menu")
	TSoftClassPtr<UEvacJoinScreenWidget> JoinScreen;

	UPROPERTY(Config, EditAnywhere, Category = "Menu")
	TSoftClassPtr<UEvacLobbyScreenWidget> LobbyScreen;

	UPROPERTY(Config, EditAnywhere, Category = "Menu")
	TSoftClassPtr<UEvacSettingsScreenWidget> SettingsScreen;

	UPROPERTY(Config, EditAnywhere, Category = "Menu")
	TSoftClassPtr<UEvacQuitScreenWidget> QuitScreen;

	UPROPERTY(Config, EditAnywhere, Category = "Game")
	TSoftClassPtr<UEvacPauseScreenWidget> PauseScreen;

	UPROPERTY(Config, EditAnywhere, Category = "Game")
	TSoftClassPtr<UEvacInventoryScreenWidget> InventoryScreen;

	UPROPERTY(Config, EditAnywhere, Category = "Game")
	TSoftClassPtr<UEvacResultsWidget> ResultsScreen;

	UPROPERTY(Config, EditAnywhere, Category = "Game")
	TSoftClassPtr<UEvacHUDWidget> HUDWidget;

	UPROPERTY(Config, EditAnywhere, Category = "Game")
	TSoftClassPtr<UEvacInteractionPromptWidget> PromptWidget;

	UPROPERTY(Config, EditAnywhere, Category = "Game")
	TSoftClassPtr<UEvacLeanHintWidget> LeanHints;
};
