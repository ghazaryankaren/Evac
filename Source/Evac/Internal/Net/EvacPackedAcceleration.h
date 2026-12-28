#pragma once

#include "CoreMinimal.h"
#include "EvacPackedAcceleration.generated.h"

/**
 * A character's acceleration packed into three bytes for the other clients. By default they get only position and velocity, but
 * the start and stop animations need to know whether the player is still pushing the stick. Animation does not need full
 * precision, so each part is stored relative to the character's max acceleration.
 */
USTRUCT()
struct FEvacPackedAcceleration
{
	GENERATED_BODY()

	/** MaxAcceleration is the character's own. If it is zero, the result is zero. */
	static FEvacPackedAcceleration Pack(const FVector& Acceleration, const float MaxAcceleration);

	/** MaxAcceleration must be the value passed to Pack. */
	FVector Unpack(const float MaxAcceleration) const;

	bool operator==(const FEvacPackedAcceleration& Other) const
	{
		return Heading == Other.Heading && Strength == Other.Strength && Vertical == Other.Vertical;
	}

	bool operator!=(const FEvacPackedAcceleration& Other) const
	{
		return !(*this == Other);
	}

	/** Horizontal direction, a full turn in 256 steps. */
	UPROPERTY()
	uint8 Heading = 0;

	/** Horizontal magnitude: 0 is none, 255 is max acceleration. */
	UPROPERTY()
	uint8 Strength = 0;

	/** Vertical component: -127 is max acceleration down, 127 is max up. */
	UPROPERTY()
	int8 Vertical = 0;
};
