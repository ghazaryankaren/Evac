#pragma once

#include "CoreMinimal.h"
#include "EvacBodyAnimTuning.generated.h"

USTRUCT()
struct FEvacBodyAnimTuning
{
	GENERATED_BODY()

	/**
	 * Play rate of the clips while the character is stopping. Above 1, because the survivors brake harder than the actors in the
	 * clips did and their feet would keep sliding.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0.5", ClampMax = "2.0"))
	float MotionStopRate = 1.25f;

	/** After standing for this long, the state machine's idle takes over. Until then the stop clip settles. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", Units = "s"))
	float MotionSettleTime = 0.45f;

	/** The state machine's landing plays for this long before motion matching can take over. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", Units = "s"))
	float MotionAfterLandingTime = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0"))
	float SteerIKBlendSpeed = 8.f;

	/** How fast the carrying arm and foot placement blend in and out; higher is faster. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0"))
	float CarryArmBlendSpeed = 8.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0"))
	float LeftHandGripBlendSpeed = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", ClampMax = "45", Units = "deg"))
	float LeanAngle = 24.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", Units = "cm"))
	float LeanPelvisShift = 18.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0"))
	float LeanSpeed = 9.f;

	/** A motion matching clip can bend the torso forward this far. Beyond that, only part of the bend is shown, see StoopShare. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", Units = "deg"))
	float StoopLimit = 22.f;

	/** Share of the bend beyond StoopLimit that is removed. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", ClampMax = "1"))
	float StoopShare = 0.65f;

	/** How fast that correction follows the clip; higher is faster. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0"))
	float StoopSpeed = 20.f;

	/** How fast the barrel follows the point under the crosshair; higher is faster. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0"))
	float AimPointSpeed = 14.f;

	/** Maximum rotation of the spine toward the point under the crosshair. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", ClampMax = "90", Units = "deg"))
	float MaxAimPointTurn = 55.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0"))
	float AimingBlendSpeed = 12.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0"))
	float RestPoseBlendOutSpeed = 6.f;

	/** The current direction keeps its animation this far past its sector before the next one takes over. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", ClampMax = "40", Units = "deg"))
	float CardinalDirectionDeadZone = 10.f;

	/** Input below this share of full tilt means a walk. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", ClampMax = "1"))
	float WalkInputThreshold = 0.5f;

	/** A speed this much above the run speed means a sprint. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", Units = "cm/s"))
	float SprintSpeedMargin = 50.f;

	/** The feet start a turn in place when the body has turned this far ahead of them. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", ClampMax = "180", Units = "deg"))
	float TurnInPlaceAngle = 50.f;

	/** The feet never lag more than this; beyond it they are dragged along. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", ClampMax = "180", Units = "deg"))
	float RootYawOffsetLimit = 120.f;

	/** How fast the offset returns to zero while the character moves; higher is faster. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0"))
	float RootYawOffsetBlendOutSpeed = 8.f;

	/**
	 * The start state hands over to the cycle when its animation has progressed this far. The rest of a start animation is plain
	 * jogging, which the cycle plays better with stride warping.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", ClampMax = "1"))
	float StartToCycleProgress = 0.4f;

	/** A state's animation counts as finished beyond this share of its length, so that the next state blends in before the end. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", ClampMax = "1"))
	float StateAnimationFinishedProgress = 0.9f;

	/** The landing animation starts when the ground is closer than this. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", Units = "cm"))
	float LandingDistance = 150.f;

	/** The jump apex animation starts this long before the apex. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac", meta = (ClampMin = "0", Units = "s"))
	float JumpApexLeadTime = 0.4f;

	/** Curve with the weight of a turn-in-place animation in the pose. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac")
	FName TurnYawWeightCurveName = TEXT("TurnYawWeight");

	/** Curve with the yaw that a turn-in-place animation still has to turn, in degrees multiplied by that weight. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac")
	FName RemainingTurnYawCurveName = TEXT("RemainingTurnYaw");
};
