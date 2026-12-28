#include "Settings/EvacMapSettings.h"

#include "Engine/World.h"

FString UEvacMapSettings::GetMainMenuMap()
{
	return GetDefault<UEvacMapSettings>()->MainMenu.GetLongPackageName();
}

FString UEvacMapSettings::GetLobbyMap()
{
	return GetDefault<UEvacMapSettings>()->Lobby.GetLongPackageName();
}

FString UEvacMapSettings::GetGameMap()
{
	return GetDefault<UEvacMapSettings>()->Game.GetLongPackageName();
}
