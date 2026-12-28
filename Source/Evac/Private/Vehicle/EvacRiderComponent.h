#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "EvacRiderComponent.generated.h"

class AActor;
class AEvacSurvivorCharacter;
class AEvacVehicle;
class USceneComponent;

/**
 * The survivor's place in a vehicle or in the helicopter: getting in and out, and the collision, which stays off until the
 * capsule is clear of the vehicle.
 */
UCLASS(ClassGroup = (Evac))
class UEvacRiderComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacRiderComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Returns the vehicle or the helicopter in which the survivor sits, null on foot. */
	AActor* GetVehicle() const
	{
		return Vehicle;
	}

	/** Whether the vehicle keeps the survivor from walking: seated, still attached to the seat or still inside its shape. */
	bool IsHeld() const;

	/** Server only. Whether the survivor is at the wheel and a player drives. The player's controller then possesses the vehicle. */
	bool IsPlayerDriving() const;

	/**
	 * Server only. Attaches the character to a seat with movement and collision off. Clients follow through replication. Logs a
	 * warning for a null vehicle or seat.
	 */
	void Enter(AActor* InVehicle, USceneComponent* Seat);

	/** Server only. Puts the character on foot at an exit spot that the vehicle found. */
	void Exit(const FVector& Location, const FRotator& Rotation);

	/** Server only. Puts a survivor who goes down in a seat outside by the door, whatever the vehicle's speed. */
	void ThrowOut();

	/** Called when a change of the survivor's attachment has arrived from the server. */
	void OnAttachmentChanged();

	/** Shows this player a message about their vehicle, such as why they cannot get out. Local player only. */
	void ShowMessage(const FText& Message);

	UFUNCTION(Client, Reliable)
	void ClientShowMessage(const FText& Message);

	/**
	 * Tells the driver's client about the exit before the replicated properties arrive, so that it can place the character before
	 * the collision is back on. Otherwise the capsule would push the vehicle from inside.
	 */
	UFUNCTION(Client, Reliable)
	void ClientPlaceAfterExit(FVector_NetQuantize Location, FRotator Rotation);

	/**
	 * Tells the server that this player has seen the locked prompt at the vehicle's door. The prompt is drawn only on the
	 * player's own machine, and the objectives need to know.
	 */
	UFUNCTION(Server, Reliable)
	void ServerNoteLocked(AEvacVehicle* LockedVehicle);

	/** A passenger pressed the interact button, which means getting out. */
	UFUNCTION(Server, Reliable)
	void ServerRequestExit();

	/** Broadcast on every machine when the survivor gets into or out of a vehicle, see GetVehicle. */
	FSimpleMulticastDelegate OnVehicleChanged;

private:
	/** Never null: only a survivor has this component. */
	AEvacSurvivorCharacter* GetOwningSurvivor() const;

	/**
	 * Detaches the character from the seat and moves them to the exit spot on this machine. The driver's client does it as soon
	 * as the vehicle tells it to, or the character would stand in the cab until the correction arrives.
	 */
	void PlaceAfterExit(const FVector& Location, const FRotator& Rotation);

	UFUNCTION()
	void OnRep_Vehicle();

	/**
	 * Turns the movement and the capsule's collision off in a vehicle and back on outside, on every machine. A character still
	 * attached to the seat or still inside the vehicle's shape counts as inside: on a client the parts of an exit arrive in no
	 * fixed order, and a colliding capsule inside the cab would push the vehicle. Checked again until the character is out.
	 */
	void ApplyState();

	/** Whether the capsule overlaps the shape of the vehicle that it just left. */
	bool IsInsideLastVehicle() const;

	UPROPERTY(Transient, ReplicatedUsing = OnRep_Vehicle)
	TObjectPtr<AActor> Vehicle;

	/** The vehicle at the last OnVehicleChanged broadcast. */
	TWeakObjectPtr<AActor> ToldVehicle;

	/** The vehicle that the character last sat in. The capsule's collision stays off until it is clear of the vehicle's shape. */
	TWeakObjectPtr<AActor> LastVehicle;

	/**
	 * Driver's client only. The character has to be moved to the exit spot once more when the detach arrives: the engine then
	 * applies the last replicated position again, an old one at the seat.
	 */
	bool bPendingPlacement = false;

	FVector PendingLocation = FVector::ZeroVector;
	FRotator PendingRotation = FRotator::ZeroRotator;

	/** Checks again whether the capsule is clear of the vehicle's shape. */
	FTimerHandle ExitCheckTimerHandle;

	/** World time when the collision comes back on no matter what, s. 0 while no exit is in progress. */
	double ExitDeadline = 0.0;
};
