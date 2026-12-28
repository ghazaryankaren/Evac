#pragma once

#include "CoreMinimal.h"

/**
 * Blackboard keys that the controller writes for a Behavior Tree. They are all the tree sees of the enemy's knowledge: Blackboard
 * decorators on Target and Alerted abort its branches.
 *
 *   Selector
 *     Fight   [Target is set, aborts both]      service: target in reach
 *       Swing      [TargetInReach, aborts both]
 *       Approach
 *     Search  [Alerted, aborts both]
 *     Patrol
 */
namespace UE::Evac::Blackboard
{
	/** Object: the enemy's current target. */
	extern const FName Target;

	/** Bool: the enemy was alerted and has not stood down yet. */
	extern const FName Alerted;
}
