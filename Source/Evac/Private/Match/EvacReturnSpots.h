#pragma once

#include "CoreMinimal.h"

class AEvacCheckpoint;
class AEvacSurvivorCharacter;
class AEvacVehicle;
class UWorld;

/** Finds where the survivors and their vehicle can come back, away from the enemies. Server only. */
struct FEvacReturnSpots
{
	/**
	 * Returns where the survivors come back on foot, one spot for each in the same order: at the checkpoint, next to its vehicle if
	 * it has one, or at the player starts.
	 *
	 * @param Checkpoint Null before the first checkpoint.
	 */
	static TArray<FTransform> FindReturnSpots(const UWorld* World, const AEvacCheckpoint* Checkpoint,
		const TArray<AEvacSurvivorCharacter*>& Survivors);

	/**
	 * Returns the spots next to a vehicle: at its doors when no enemy is near it, otherwise side by side at the newest point of
	 * its trail that is out of the enemies' reach. Empty when there is no room.
	 */
	static TArray<FTransform> FindVehicleReturnSpots(const AEvacVehicle* Vehicle, const TArray<AEvacSurvivorCharacter*>& Survivors);

	/**
	 * Stops the vehicle where it is, or moves it back along its trail if an enemy is near. Returns false if there is no place for
	 * it.
	 */
	static bool PutOutOfReach(AEvacVehicle* Vehicle);
};
