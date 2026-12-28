#pragma once

#include "CoreMinimal.h"
#include "Animation/EvacAnimTypes.h"
#include "EvacLocomotionSolver.generated.h"

struct FEvacAnimInputs;
struct FEvacBodyAnimTuning;

/**
 * Works out how the body moves: its gait and directions, the distance to a stop, a pivot and the ground, and how far the feet lag behind a
 * turning capsule. The transition rules and the locomotion layers read it. Worker thread only.
 */
USTRUCT()
struct FEvacLocomotionSolver
{
	GENERATED_BODY()

	/** Makes the next update start with no distance covered and no root yaw offset. */
	void Restart();

	void Update(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds);

	/** Applies the mode from the last RequestRootYawOffsetMode. A request lasts for one update: without a new one the offset blends out. */
	void UpdateRootYawOffset(const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds);

	void RequestRootYawOffsetMode(const EEvacRootYawOffsetMode Mode);

	/** Discards the curve data of the previous turn. */
	void BeginTurnInPlace();

	/**
	 * Subtracts the yaw that a turn-in-place animation has turned since the last update from the root yaw offset.
	 *
	 * @param Weight Weight of the turn animation in the pose, 0 to 1.
	 * @param WeightedTurnYaw Yaw that is left to turn, degrees, multiplied by that weight.
	 */
	void ApplyTurnYawCurve(const float Weight, const float WeightedTurnYaw);

	/** Called by the start state to report the progress of its animation, 0 to 1, for ShouldEnterCycle. */
	void SetStartAnimationProgress(const float NormalizedTime, const EEvacCardinalDirection InStartDirection);

	/** Called by the layers to report the progress of the current state's animation, 0 to 1. Every state resets it on entry. */
	void SetStateAnimationProgress(const float NormalizedTime);

	bool ShouldPivot() const;
	bool ShouldLeavePivot() const;
	bool ShouldEnterCycle(const FEvacBodyAnimTuning& Tuning) const;
	bool ShouldTurnInPlace(const FEvacBodyAnimTuning& Tuning) const;
	bool IsTurnCurveFinished() const;
	bool IsNearJumpApex(const FEvacBodyAnimTuning& Tuning) const;
	bool ShouldLand(const FEvacBodyAnimTuning& Tuning) const;
	bool IsStateAnimationFinished(const FEvacBodyAnimTuning& Tuning) const;

	EEvacGait GetGait() const
	{
		return Gait;
	}
	bool IsOnGround() const
	{
		return bIsOnGround;
	}
	bool IsJumping() const
	{
		return bIsJumping;
	}

	/** False while a jump is still rising. */
	bool IsFalling() const
	{
		return bIsFalling;
	}
	bool IsCrouched() const
	{
		return bCrouched;
	}

	/** The character has input but is not moving, so the legs stand still instead of running in place. */
	bool IsBlocked() const
	{
		return bBlocked;
	}
	bool HasVelocity() const
	{
		return bHasVelocity;
	}
	bool HasAcceleration() const
	{
		return bHasAcceleration;
	}

	/** On the ground plane, relative to the capsule's forward. Zero while the character is blocked. */
	const FVector& GetLocalVelocity() const
	{
		return LocalVelocity2D;
	}

	/** On the ground plane, relative to the capsule's forward. Zero while the character is blocked. */
	const FVector& GetLocalAcceleration() const
	{
		return LocalAcceleration2D;
	}

	EEvacCardinalDirection GetVelocityDirection() const
	{
		return LocalVelocityDirection;
	}

	/** Direction of the pivot animation: where the character was moving before turning back. */
	EEvacCardinalDirection GetPivotDirection() const
	{
		return PivotCardinalDirection;
	}

	/** On the ground plane. */
	float GetDisplacementSinceLastUpdate() const
	{
		return DisplacementSinceLastUpdate;
	}

	/** Measured from the ground actually covered, not from the movement component's velocity. */
	float GetDisplacementSpeed() const
	{
		return DisplacementSpeed;
	}

	/** Relative to the lower body, which the root yaw offset turns: 0 is forward, positive is right. */
	float GetVelocityAngle() const
	{
		return LocalVelocityDirectionAngleWithOffset;
	}

	/** Angle between the actual movement and the direction of the current animation, degrees. */
	float GetOrientationWarpingAngle() const
	{
		return OrientationWarpingAngle;
	}

	/** Predicted while the character slides to a stop without input. 0 while there is movement input. */
	float GetDistanceToStop() const
	{
		return DistanceToStop;
	}

	/** 0 outside a pivot. */
	float GetDistanceToPivot() const
	{
		return DistanceToPivot;
	}

	/** Whether the character is still sliding against the input. */
	bool IsMovingTowardPivot() const
	{
		return bIsMovingTowardPivot;
	}

	/** How far the ground is below the capsule, cm. 0 when the character is not falling. */
	float GetGroundDistance() const
	{
		return GroundDistance;
	}

	/** Yaw of the lower body relative to the capsule. */
	float GetRootYawOffset() const
	{
		return RootYawOffset;
	}

private:
	void UpdateLocation(const FEvacAnimInputs& Inputs, const float DeltaSeconds);
	void UpdateBlocked(const FEvacAnimInputs& Inputs, const float DeltaSeconds);
	void UpdateVelocity(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning);
	void UpdateAcceleration(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning);
	void UpdateState(const FEvacAnimInputs& Inputs);
	void UpdateGait(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning);
	void UpdatePredictions(const FEvacAnimInputs& Inputs);

	/** How closely the input follows the movement: 1 is the same direction, -1 the opposite. */
	double GetInputAlongVelocity() const;

	FVector WorldLocation = FVector::ZeroVector;
	FRotator WorldRotation = FRotator::ZeroRotator;
	bool bHasLocation = false;

	float DisplacementSinceLastUpdate = 0.f;
	float DisplacementSpeed = 0.f;
	float YawDeltaSinceLastUpdate = 0.f;

	bool bBlocked = false;
	float BlockedTime = 0.f;

	FVector LocalVelocity2D = FVector::ZeroVector;
	float LocalVelocityDirectionAngleWithOffset = 0.f;
	EEvacCardinalDirection LocalVelocityDirection = EEvacCardinalDirection::Forward;
	float OrientationWarpingAngle = 0.f;

	FVector LocalAcceleration2D = FVector::ZeroVector;
	EEvacCardinalDirection PivotCardinalDirection = EEvacCardinalDirection::Forward;

	// These are properties only so that a running character can be inspected in the Details panel and from Python.

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Evac")
	bool bHasVelocity = false;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Evac")
	bool bHasAcceleration = false;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Evac")
	bool bIsOnGround = true;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Evac")
	EEvacGait Gait = EEvacGait::Run;

	bool bIsJumping = false;
	bool bIsFalling = false;
	bool bCrouched = false;

	/** 0 when the character is not rising. */
	float TimeToJumpApex = 0.f;

	float GroundDistance = 0.f;
	float DistanceToStop = 0.f;
	float DistanceToPivot = 0.f;
	bool bIsMovingTowardPivot = false;

	float RootYawOffset = 0.f;
	EEvacRootYawOffsetMode RequestedRootYawOffsetMode = EEvacRootYawOffsetMode::BlendOut;
	float PreviousRemainingTurnYaw = 0.f;
	bool bHasPreviousRemainingTurnYaw = false;
	bool bTurnCurveFinished = true;

	float StartAnimationProgress = 0.f;
	EEvacCardinalDirection StartDirection = EEvacCardinalDirection::Forward;
	float StateAnimationProgress = 0.f;
};
