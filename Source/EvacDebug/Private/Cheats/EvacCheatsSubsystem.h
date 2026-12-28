#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "EvacCheatsSubsystem.generated.h"

class APlayerController;
class ULocalPlayer;

/**
 * Gives each local player a cheat manager in the editor's play sessions and in automated test runs. The game mode allows cheats
 * only in single-player, and the debug commands are cheats, so without this they would not work on a client or a listen server. A
 * normal run of the game is not affected.
 */
UCLASS()
class UEvacCheatsSubsystem final : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	static UEvacCheatsSubsystem* Get(const ULocalPlayer* LocalPlayer);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;
};
