#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "EvacReturnComponent.generated.h"

class AEvacCheckpoint;
class AEvacSurvivorCharacter;
class AEvacVehicle;

/** Brings the survivors back after all of them went down, and remembers the checkpoint or vehicle they come back to. */
UCLASS(ClassGroup = (Evac))
class UEvacReturnComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Called when a survivor goes down. If no one is left standing, all of them come back shortly. */
	void OnSurvivorFell();

	/** Called when a survivor reaches a checkpoint. It becomes the current one unless it is an earlier one. */
	void OnCheckpointReached(AEvacCheckpoint* Checkpoint);

	/**
	 * Called when someone starts driving a fueled vehicle. Until a survivor reaches the next checkpoint on the map, this vehicle
	 * is the checkpoint: downed survivors come back sitting in it.
	 */
	void OnDriveStarted(AEvacVehicle* Vehicle, AEvacSurvivorCharacter* Driver);

	/** Puts a survivor who fell out of the world back at the last checkpoint, with the health they had. */
	void ReturnFallenSurvivor(AEvacSurvivorCharacter* Survivor);

	/** Drops a return that is waiting for its delay. */
	void CancelReturn();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/**
	 * Brings all survivors back with full health: into the vehicle they were driving, to the last checkpoint, or to the player
	 * starts.
	 */
	void ReturnToCheckpoint();

	/**
	 * Brings all survivors back with full health into the vehicle they were driving, with the last driver at the wheel. Returns
	 * false without such a vehicle, without a player to drive it, without a place for it far enough from the enemies, or when the
	 * driver cannot sit down.
	 */
	bool ReturnIntoVehicle(const TArray<AEvacSurvivorCharacter*>& Survivors);

	/**
	 * Teleports a survivor to their spot and turns them to face its direction. Does nothing for null. An Index past the last spot
	 * wraps around, and an empty list logs a warning.
	 */
	static void PlaceAtReturnSpot(AEvacSurvivorCharacter* Survivor, const TArray<FTransform>& Spots, const int32 Index);

	/** Delay between the last survivor going down and the return, so that the players see what happened. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Checkpoints", meta = (ClampMin = "0", Units = "s"))
	float ReturnDelay = 2.f;

	/** Null before the first checkpoint. */
	UPROPERTY(Transient)
	TObjectPtr<AEvacCheckpoint> LastCheckpoint;

	/** The vehicle that the survivors come back into, from the start of the drive to the next checkpoint on the map. */
	TWeakObjectPtr<AEvacVehicle> DriveVehicle;

	TWeakObjectPtr<AEvacSurvivorCharacter> LastDriver;

	FTimerHandle ReturnTimerHandle;
};
