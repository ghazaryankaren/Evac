#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvacVehicleSeatsComponent.generated.h"

class AEvacSurvivorCharacter;
class AEvacVehicle;

/**
 * Manages who sits in the vehicle: the doors, getting in and getting out. What a driver means for the engine is up to the
 * vehicle.
 */
UCLASS(ClassGroup = (Evac))
class UEvacVehicleSeatsComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	struct FTaken
	{
		bool bDriver = false;
		bool bPassenger = false;
	};

	UEvacVehicleSeatsComponent();

	/** Server only. Returns false if the character is not allowed to. Bots never drive. */
	bool BoardAsDriver(AEvacSurvivorCharacter* Character);

	/** Server only. Returns false if the character is not allowed to. A player then looks through the vehicle's camera. */
	bool BoardAsPassenger(AEvacSurvivorCharacter* Character);

	/**
	 * Server only. Fails if the vehicle is too fast or has no free spot beside it, and tells the player why. With bForced the
	 * character gets out at any speed, onto the roof if there is no other room.
	 */
	bool ExitOccupant(AEvacSurvivorCharacter* Character, const bool bForced);

	/**
	 * Server only. Like ExitOccupant, but picks the first spot with a complete navigation path to Goal, world space. The parked
	 * vehicle may block a street itself, and a bot on the wrong side of it would be cut off. Uses any free spot if none has a
	 * path.
	 */
	bool ExitOccupantToward(AEvacSurvivorCharacter* Character, const FVector& Goal);

	UFUNCTION(Server, Reliable)
	void ServerRequestExit();

	/**
	 * Returns the living occupant in the seat nearer to InPoint, world space, or null. OutDamageMultiplier is the share of the
	 * damage that gets through the cab, 0 to 1.
	 */
	AEvacSurvivorCharacter* GetOccupantHitAt(const FVector& InPoint, float& OutDamageMultiplier) const;

	/**
	 * Returns 0 for the driver's seat, 1 for the passenger's, INDEX_NONE when neither is taken. Point is in the same space as the
	 * seat locations.
	 */
	static int32 FindNearestTakenSeat(const FVector& Point, const FVector& DriverLocation, const FVector& PassengerLocation,
		const FTaken& Taken);

	AEvacSurvivorCharacter* GetDriver() const
	{
		return Driver;
	}

	AEvacSurvivorCharacter* GetPassenger() const
	{
		return Passenger;
	}

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * The driver has changed or left. On the server the controller is still on the character at this point. On a client the
	 * player's pawn may change either before or after this.
	 */
	FSimpleMulticastDelegate OnDriverChanged;

protected:
	virtual void BeginPlay() override;

private:
	/** Never null: only a vehicle has this component. */
	AEvacVehicle* GetVehicle() const;

	void SetUseConditions();

	UFUNCTION()
	void OnDriverDoorUsed(AEvacSurvivorCharacter* Character);

	UFUNCTION()
	void OnPassengerDoorUsed(AEvacSurvivorCharacter* Character);

	void OnTippedChanged();

	/** Server only. */
	void UpdateDoors();

	/** Server only. With a null Goal, the first free spot will do. */
	bool ExitOccupantImpl(AEvacSurvivorCharacter* Character, const bool bForced, const FVector* Goal);

	/** Server only. */
	void EmptySeat(const bool bDriverSeat);

	/** Server only. */
	void RefuseExit(AEvacSurvivorCharacter* Character, const FText& Reason);

	UFUNCTION(Client, Reliable)
	void ClientExitRefused(const FText& Reason);

	UFUNCTION()
	void OnRep_Driver();

	UPROPERTY(Transient, ReplicatedUsing = OnRep_Driver)
	TObjectPtr<AEvacSurvivorCharacter> Driver;

	UPROPERTY(Transient, Replicated)
	TObjectPtr<AEvacSurvivorCharacter> Passenger;
};
