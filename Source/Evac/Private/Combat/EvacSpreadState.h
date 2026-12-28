#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class UEvacWeaponDefinition;

/**
 * Spread of the firearm in a player's hands over time. Shots land inside this cone and the crosshair draws the same cone, so the
 * player sees what the gun does. It knows nothing about the world: the character updates it.
 */
struct FEvacSpreadState
{
	struct FStance
	{
		bool bAiming = false;

		/** Off the ground, which counts as a full run regardless of MoveShare. */
		bool bInAir = false;

		/** Speed as a share of the run speed, 0 to 1. A sprint counts as 1. */
		float MoveShare = 0.f;
	};

	/** Resets the spread when the weapon changes. Weapon is null if no firearm is in hand. */
	void Tick(const UEvacWeaponDefinition* Weapon, const FStance& Stance, const float DeltaSeconds);

	void AddShot(const UEvacWeaponDefinition* Weapon);

	/** Returns the half angle of the cone, capped at the weapon's limit, degrees. 0 without a weapon. */
	float GetAngle(const UEvacWeaponDefinition* Weapon) const;

private:
	TWeakObjectPtr<const UEvacWeaponDefinition> LastWeapon;

	/** Half angle from the stance, eased between hip fire and aiming. Negative until the first tick. */
	float Base = -1.f;

	/** Extra half angle from movement, eased. */
	float Movement = 0.f;

	/** Extra half angle from firing. Recovers over time. */
	float Bloom = 0.f;
};
