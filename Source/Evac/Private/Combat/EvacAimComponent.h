#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacAimHistory.h"
#include "Combat/EvacSpreadState.h"
#include "Components/ActorComponent.h"
#include "EvacAimComponent.generated.h"

class AEvacSurvivorCharacter;

/**
 * How a survivor aims: the raised gun, the lean out of cover, the spread of the shots, and whether the head shows over a wall.
 *
 * Ticks only while the player on this machine controls the survivor. Switch the tick and never SetActive: the active flag is
 * replicated, and the server would turn the component off on the guest's own machine.
 */
UCLASS(ClassGroup = (Evac))
class UEvacAimComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacAimComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

	/** Keeps the spread in step with the stance and the weapon in hand. */
	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Server only. Called when the aim ability starts or ends, to let the other players know. */
	void SetAimingDownSights(const bool bInAiming);

	/** The owner and the server know it at once from the ability's tag, the other players from the replicated flag. */
	bool IsAimingDownSights() const;

	/** Leans to a side, -1 to 1, and tells the server. */
	void SetLean(const int32 Side);

	/** Stands upright once the controller is gone. Runs on both the server and the owner's machine, so nothing has to be sent. */
	void ForgetLean();

	/** See AEvacCharacter::GetLean. */
	int32 GetLean() const
	{
		return IsAimingDownSights() ? static_cast<int32>(LeanSide) : 0;
	}

	/**
	 * Gives the half-angle of the next shot's spread, degrees. It depends on the stance, the speed and the recent shots. Returns
	 * false for the bot and without a firearm in hand.
	 */
	bool TryGetSpread(float& OutDegrees) const;

	/** Returns the half-angle that the crosshair shows, degrees: the shot spread plus the pellet cone of a shotgun. */
	float GetCrosshairSpread() const;

	/** Widens the spread after a shot fired on this machine. */
	void NoteShotFired();

	/** Server only. The head of a crouched shooter counts as up for a while, see IsHeadDown. */
	void NoteShotOnServer();

	/** Server only. Called after every move of a remote player, see FEvacAimHistory. */
	void NoteMoveOnServer();

	/** Server only. Empty for whoever aims on the server itself, the host and the bot: their shots are never late. */
	TConstArrayView<FEvacAimHistory::FSample> GetPastAims() const;

	/** Down while crouched, unless aiming or having just fired. The hair may still show over the wall. */
	bool IsHeadDown() const;

private:
	/** Never null: only a survivor has this component. */
	AEvacSurvivorCharacter* GetOwningSurvivor() const;

	UFUNCTION(Server, Reliable)
	void ServerSetLean(int8 Side);

	/** Share of the standing spread that is left while crouched. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Aim", meta = (ClampMin = "0.1", ClampMax = "1"))
	float CrouchSpreadShare = 0.7f;

	/** How long after a shot the head of a crouched shooter counts as up, see IsHeadDown. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Aim", meta = (ClampMin = "0", Units = "s"))
	float HeadUpAfterShot = 1.5f;

	/** Whether the aim ability is active, for the other players. The owner has the ability's tag. */
	UPROPERTY(Transient, Replicated)
	bool bAimingDownSights = false;

	/** -1 left, 0 upright, 1 right. The owner sets it, and the server passes it on to the others. */
	UPROPERTY(Transient, Replicated)
	int8 LeanSide = 0;

	/** The spread of the shots fired on this machine. */
	FEvacSpreadState Spread;

	/** Server only. World time of the last shot, s. */
	double LastShotTime = -100.0;

	/** Server only. */
	FEvacAimHistory PastAims;
};
