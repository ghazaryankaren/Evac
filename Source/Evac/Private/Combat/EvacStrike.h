#pragma once

#include "CoreMinimal.h"

class AActor;
class UEvacGrenadeDefinition;
class UWorld;
struct FHitResult;

/**
 * What a bullet or a blast does to objects. Kept apart from the weapons because handheld guns, the vehicle's gun, the grenade and
 * the barrel all need it. What the server does here reaches the other machines through the replication of the objects themselves.
 */
struct FEvacStrike
{
	/** Properties of one bullet. Created for a single call and never stored, so By is a raw pointer. */
	struct FBullet
	{
		/** Momentum passed to a loose object, kg * cm/s. */
		float Momentum = RifleMomentum;

		/** Damage to a breakable block. 0 for handheld weapons: they do not break blocks. */
		float BlockDamage = 0.f;

		/** Dealt only to an explosive barrel. */
		float Damage = 0.f;

		AActor* By = nullptr;
	};

	/** Server only. Affects objects only, does not hurt characters. Direction may have any length. */
	static void Strike(const FHitResult& Hit, const FVector& Direction, const FBullet& Bullet);

	/**
	 * Server only. Applies a blast to objects. An IEvacStrikeTarget reacts in its own way, and the rest are pushed. Momentum is
	 * what a loose object at the center receives, kg * cm/s. Ignored is the object that blew up.
	 */
	static void Blast(UWorld* World, const FVector& Center, const float Radius, const float Momentum, AActor* Ignored, AActor* By);

	/**
	 * Server only. Applies a blast to characters. Hurts everyone within the radius who is not behind a wall or a closed door,
	 * depending on the distance. Source counts as part of its own team. Ignored is the object that blew up.
	 */
	static void HurtAround(UWorld* World, const FVector& Center, const UEvacGrenadeDefinition* Data, AActor* Source, const AActor* Ignored);

	/** Returns Momentum (kg * cm/s) divided by Mass (kg), at most FastestKnock. 0 without a mass. */
	static float GetKnockSpeed(const float Momentum, const float Mass);

	// Momentum values, kg * cm/s. For a blast, the value is at its center. RifleMomentum is used by all handheld guns.

	static constexpr float RifleMomentum = 900.f;
	static constexpr float TurretMomentum = 1500.f;
	static constexpr float GrenadeMomentum = 9000.f;
	static constexpr float BarrelMomentum = 20000.f;

	/** Maximum speed a knock can give an object: anything faster does not look like a knock. */
	static constexpr float FastestKnock = 700.f;
};
