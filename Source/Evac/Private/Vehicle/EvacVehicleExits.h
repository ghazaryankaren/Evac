#pragma once

#include "CoreMinimal.h"

class AActor;
class AEvacSurvivorCharacter;
class AEvacVehicle;

/** Finds where a survivor can stand beside a vehicle. Every location is the center of their capsule, world space. */
struct FEvacVehicleExits
{
	/**
	 * Server only. Finds a spot for an occupant who is getting out. False if there is no room.
	 *
	 * @param bInForced Always finds a spot, on the other side of the vehicle or on its roof if need be.
	 * @param InGoal The spot should have a path to this point, world space. Null: the first free one will do.
	 */
	static bool FindFor(const AEvacVehicle* InVehicle, const AEvacSurvivorCharacter* InCharacter, const bool bInForced,
		const FVector* InGoal, FVector& OutLocation);

	/**
	 * Server only. Finds a spot for a survivor who respawns, facing along the vehicle. False if there is none.
	 *
	 * @param InTaken Spots already given to others. The new one is at least a capsule away from them.
	 */
	static bool FindReturnSpot(const AEvacVehicle* InVehicle, const AEvacSurvivorCharacter* InCharacter, const bool bInDriverSideFirst,
		const TArray<FTransform>& InTaken, FTransform& OutSpot);

	/**
	 * Whether there is no room at the driver's door. Characters standing there do not count, because they move away. Works on any machine,
	 * because prompts depend on it.
	 */
	static bool IsDriverDoorBlocked(const AEvacVehicle* Vehicle, const AEvacSurvivorCharacter* Character);

private:
	/** InOffsets are in vehicle space with yaw only, tried in order. InIgnored are actors that do not block a spot. */
	static bool FindLocation(const AEvacVehicle* InVehicle, const AEvacSurvivorCharacter* InCharacter, const TArray<FVector>& InOffsets,
		FVector& OutLocation, const TArray<AActor*>& InIgnored = {});

	/** Same as FindLocation, but returns the first spot with a complete navigation path to InGoal, world space. */
	static bool FindLocationWithWayTo(const AEvacVehicle* InVehicle, const AEvacSurvivorCharacter* InCharacter,
		const TArray<FVector>& InOffsets, const FVector& InGoal, FVector& OutLocation);
};
