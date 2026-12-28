#pragma once

#include "CoreMinimal.h"

class AActor;
class AEvacCharacter;
class UWorld;
struct FCollisionObjectQueryParams;
struct FCollisionQueryParams;
struct FHitResult;

/**
 * Finds where a shot along a line stops. A query by object type is blocked by everything of that type regardless of its
 * responses, so it also hits triggers and walls that block only characters. A shot stops only at something visible (it blocks the
 * visibility channel), at a vehicle and at a living character. It passes through a body on the ground.
 */
struct FEvacShotTrace
{
	/** The object types that a shot can hit: the world, characters, vehicles and loose objects. */
	static FCollisionObjectQueryParams GetShotObjects();

	static bool CanStopShot(const FHitResult& Hit);

	/**
	 * Returns false if nothing stops the shot or there is no world; do not read OutHit then. InParams lists what the shot ignores
	 * from the start.
	 */
	static bool FindStop(const UWorld* InWorld, FHitResult& OutHit, const FVector& InStart, const FVector& InEnd,
		const FCollisionObjectQueryParams& InObjects, const FCollisionQueryParams& InParams);

	/** Whether a wall or a closed door stands between two points. Vehicles, characters and loose objects give no cover. */
	static bool IsCovered(const UWorld* InWorld, const FVector& InFrom, const FVector& InTo, const FCollisionQueryParams& InParams);

	/**
	 * Whether cover hides both the center and the head of Target from a point, so that neither a blast nor a melee hit from there can reach
	 * it. Ignored, which may be null, and Target's own vehicle give no cover.
	 */
	static bool IsHidden(const AEvacCharacter* Target, const FVector& From, const AActor* Ignored);

	/** Whether Target is hidden from Attacker's eyes. */
	static bool IsCoveredFromBlow(const AEvacCharacter* Attacker, const AEvacCharacter* Target);
};
