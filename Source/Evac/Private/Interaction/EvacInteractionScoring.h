#pragma once

#include "CoreMinimal.h"

/** Picks what the player is looking at. Kept apart from the component so that it can be tested alone. */
namespace UE::Evac::Interaction
{
	/** Returns degrees. Both locations are in world space. */
	float GetAimAngle(const FVector& ViewLocation, const FVector& ViewDirection, const FVector& TargetLocation);

	/**
	 * Returns the index of the smallest of Angles, INDEX_NONE if there are none. CurrentIndex, which may be INDEX_NONE, is kept
	 * unless another angle is smaller by more than SwitchThreshold, so that the prompt does not flicker between two targets side
	 * by side.
	 */
	int32 ChooseTarget(const TConstArrayView<float> Angles, const int32 CurrentIndex, const float SwitchThreshold);
}
