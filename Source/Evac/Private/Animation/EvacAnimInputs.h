#pragma once

#include "CoreMinimal.h"

/**
 * The data the animation needs from the character, copied on the game thread. The update on the worker thread reads only this
 * copy and never the actor itself.
 */
struct FEvacAnimInputs
{
	/** False if there was no character to read; the other fields are meaningless then. */
	bool bValid = false;

	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;

	/** Where the character aims: the control rotation, or the replicated view pitch on other clients. */
	FRotator AimRotation = FRotator::ZeroRotator;
	FVector Velocity = FVector::ZeroVector;
	FVector Acceleration = FVector::ZeroVector;
	float MaxAcceleration = 0.f;

	/** The speed that the current movement input leads to. */
	float IntendedSpeed = 0.f;
	float RunSpeed = 0.f;
	float GravityZ = 0.f;
	float GroundDistance = 0.f;
	float GroundFriction = 0.f;
	float BrakingFriction = 0.f;
	float BrakingFrictionFactor = 0.f;
	float BrakingDecelerationWalking = 0.f;
	bool bUseSeparateBrakingFriction = false;
	bool bIsMovingOnGround = false;
	bool bIsFalling = false;
	bool bInWalkZone = false;

	/** See UEvacAnimInstance::SeatPose. */
	int32 SeatPose = 0;

	/** Position of the steering wheel, from -1 (full left) to 1 (full right). */
	float Steering = 0.f;

	/** The hands should be on the rim of the steering wheel: the character is driving and no seated montage needs them. */
	bool bHandsOnRim = false;

	/** Wrist positions on the rim, in body component space. */
	FVector SteerRightHand = FVector::ZeroVector;
	FVector SteerLeftHand = FVector::ZeroVector;

	bool bCarryingGasCan = false;
	bool bToolInHand = false;
	bool bAiming = false;
	bool bCrouched = false;

	/** Lean direction: -1 left, 1 right, 0 upright. */
	int32 Lean = 0;

	/** How far the torso was bent forward in the last pose shown, degrees. */
	float Stoop = 0.f;

	/** Dead or fallen. */
	bool bDown = false;
	bool bGettingUp = false;

	/** The body is held in the pose its ragdoll came to rest in. */
	bool bShowRestPose = false;

	/** Hands that IK holds on something: see the fields with the same names in UEvacAnimInstance. */
	float RightHandIKAlpha = 0.f;
	FVector RightHandIKLocation = FVector::ZeroVector;
	FRotator RightHandIKRotation = FRotator::ZeroRotator;
	float LeftHandIKAlpha = 0.f;
	FVector LeftHandIKLocation = FVector::ZeroVector;
	float PushHandsAlpha = 0.f;
	FRotator PushLeftHandRotation = FRotator::ZeroRotator;

	/** How much the upper body follows the view, 0 to 1. */
	float AimShare = 1.f;

	/** Lean toward the object in the hands, degrees. */
	float HandsLean = 0.f;

	bool bLeftHandGrip = false;

	/** Where the left hand holds the weapon, relative to the right hand's bone. */
	FTransform LeftHandGrip = FTransform::Identity;

	/** A firearm is ready in the hands, so the barrel follows the point under the crosshair. */
	bool bAimAtPoint = false;

	/** Current direction of the barrel, in body component space. */
	FVector Barrel = FVector::ForwardVector;

	/** Direction the barrel should point in, in body component space. */
	FVector BarrelWanted = FVector::ForwardVector;
};
