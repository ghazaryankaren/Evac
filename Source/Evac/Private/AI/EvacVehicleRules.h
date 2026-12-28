#pragma once

#include "CoreMinimal.h"

/** How enemies react to a driven vehicle. Kept apart from the controller so that tests can check it without a world. */
struct FEvacVehicleRules
{
	/**
	 * A fast vehicle driving away from farther than Near is ignored, so no enemy leaves its place for a vehicle it cannot catch.
	 * ClosingSpeed is how fast the distance shrinks, negative while the vehicle drives away.
	 */
	static bool ShouldNotice(const float Distance, const float Range, const float Speed, const float ClosingSpeed);

	/** Also true a little past the range, so that enemies do not waver at its edge. */
	static bool ShouldKeepChasing(const float Distance, const float Range);

	/**
	 * Returns where a runner can intercept the vehicle: the nearest point on its course that the runner reaches no later than the
	 * vehicle. If the vehicle is too fast to intercept, returns the point where the runner comes closest to doing so. If it is
	 * driving away too fast to catch, returns the vehicle's own location. Computed on the ground plane, at the vehicle's height.
	 * LongestLead limits how far ahead of the vehicle the point may be, in seconds of its travel.
	 */
	static FVector GetMeetingPoint(const FVector& Runner, const float RunSpeed, const FVector& Vehicle, const FVector& Velocity,
		const float LongestLead);

	/** A vehicle slower than this is worth chasing even when it drives away: about the enemies' own speed. */
	static constexpr float Catchable = 400.f;

	/** Closer than this, an enemy gives chase no matter which way the vehicle drives. */
	static constexpr float Near = 2500.f;
};
