#include "Frontend/EvacLobbyPlayerController.h"

#include "Engine/World.h"
#include "EvacPlayerState.h"
#include "Frontend/EvacLobbyGameMode.h"

void AEvacLobbyPlayerController::ServerChooseSurvivor_Implementation(int32 Index)
{
	if (AEvacLobbyGameMode* Lobby = GetWorld()->GetAuthGameMode<AEvacLobbyGameMode>())
	{
		Lobby->ChooseSurvivor(GetPlayerState<AEvacPlayerState>(), Index);
	}
}

void AEvacLobbyPlayerController::ServerSetReady_Implementation(bool bReady)
{
	if (AEvacPlayerState* Own = GetPlayerState<AEvacPlayerState>())
	{
		Own->SetReady(bReady);
	}
}

void AEvacLobbyPlayerController::ServerStartGame_Implementation()
{
	if (AEvacLobbyGameMode* Lobby = GetWorld()->GetAuthGameMode<AEvacLobbyGameMode>())
	{
		Lobby->StartGame(this);
	}
}
