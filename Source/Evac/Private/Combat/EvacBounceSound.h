#pragma once

#include "CoreMinimal.h"

class AActor;
class USoundBase;

/**
 * Bounce sounds of a thrown object, such as a grenade or a smoke can. An object rolling to a stop bounces many times a second, so
 * soft bounces and bounces in quick succession are skipped.
 */
struct FEvacBounceSound
{
	struct FTuning
	{
		/** Bounces at this speed or faster play at full volume. */
		float LoudestSpeed = 0.f;

		/** Volume at LoudestSpeed; 1 is the sound as recorded. */
		float LoudestVolume = 0.f;

		/** The pitch is random between this and HighestPitch; 1 is the sound as recorded. */
		float LowestPitch = 0.f;

		float HighestPitch = 0.f;
	};

	/**
	 * Plays a random one of Sounds if the bounce is hard enough and not too soon after the last one. Does nothing without Thing
	 * or on a dedicated server.
	 */
	void Play(const AActor* Thing, const TArray<TObjectPtr<USoundBase>>& Sounds, const FVector& Place, const FVector& ImpactVelocity,
		const FTuning& Tuning);

private:
	/** World time of the last sound played. */
	float LastTime = -1.f;
};
