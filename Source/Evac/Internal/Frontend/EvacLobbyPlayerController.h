#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "EvacLobbyPlayerController.generated.h"

/** Sends a lobby player's requests to the server. */
UCLASS(MinimalAPI)
class AEvacLobbyPlayerController final : public APlayerController
{
	GENERATED_BODY()

public:
	/** Index is the survivor's place in the lobby's list. */
	UFUNCTION(Server, Reliable)
	EVAC_API void ServerChooseSurvivor(int32 Index);

	UFUNCTION(Server, Reliable)
	EVAC_API void ServerSetReady(bool bReady);

	/** Only the host's request counts. */
	UFUNCTION(Server, Reliable)
	EVAC_API void ServerStartGame();
};
