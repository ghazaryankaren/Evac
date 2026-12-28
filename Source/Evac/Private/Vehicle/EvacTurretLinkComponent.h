#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Vehicle/EvacTurretComponent.h"
#include "EvacTurretLinkComponent.generated.h"

class APlayerController;

/**
 * Carries a gunner's reports to the server. A client can call the server only through something its own connection owns, and the
 * vehicle belongs to the driver, so a passenger could not report a shot through the gun itself. The server adds this component to
 * the controller of every player who joins, and it replicates only to that player.
 */
UCLASS()
class UEvacTurretLinkComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacTurretLinkComponent();

	/** Sent only while the gun is not firing. If a report is lost, the next one makes up for it. */
	UFUNCTION(Server, Unreliable)
	void ServerAim(UEvacTurretComponent* Turret, uint16 Yaw, uint16 Pitch);

	/** The first shot also tells the server that the gun is firing. */
	UFUNCTION(Server, Unreliable)
	void ServerShot(UEvacTurretComponent* Turret, const FEvacTurretShot& Shot);

	UFUNCTION(Server, Reliable)
	void ServerCeaseFire(UEvacTurretComponent* Turret);

	/** Server only. Adds the link if the player has none. Null for a null player. */
	static UEvacTurretLinkComponent* Ensure(APlayerController* Player);

private:
	APlayerController* GetPlayer() const;
};
