#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "EvacMapSettings.generated.h"

class UWorld;

/** The maps a session goes through (Project Settings > Game > Evac Maps). The getters return names that OpenLevel accepts. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Evac Maps"))
class UEvacMapSettings final : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	EVAC_API static FString GetMainMenuMap();
	EVAC_API static FString GetLobbyMap();

	EVAC_API static FString GetGameMap();

private:
	UPROPERTY(Config, EditAnywhere, Category = "Maps")
	TSoftObjectPtr<UWorld> MainMenu;

	UPROPERTY(Config, EditAnywhere, Category = "Maps")
	TSoftObjectPtr<UWorld> Lobby;

	UPROPERTY(Config, EditAnywhere, Category = "Maps")
	TSoftObjectPtr<UWorld> Game;
};
