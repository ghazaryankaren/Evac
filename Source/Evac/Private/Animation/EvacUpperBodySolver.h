#pragma once

#include "CoreMinimal.h"

struct FEvacAnimInputs;
struct FEvacBodyAnimTuning;
struct FEvacLocomotionSolver;

/** Upper body data of the linked locomotion set. */
struct FEvacUpperBodySet
{
	bool bHasAimingPose = false;
	bool bHasHold = false;

	/** The hold is for a firearm, not for a tool. */
	bool bFirearm = false;

	/** The set has just been linked. The clip of the hold changes at once with it, so its weight must not ease. */
	bool bJustLinked = false;

	/** A weapon that was just drawn appears in the right hand immediately, so the pose must not ease from the previous set. */
	bool bJustDrawn = false;
};

/** Each value is described at the field of UEvacAnimInstance with the same name. */
struct FEvacUpperBodyPose
{
	float AimingAlpha = 0.f;
	float HoldAlpha = 0.f;
	float GripAlpha = 0.f;
	float LeftHandGripAlpha = 0.f;
	FVector LeftHandGripLocation = FVector::ZeroVector;
	FRotator LeftHandGripRotation = FRotator::ZeroRotator;
	float AimPitch = 0.f;
	float AimYaw = 0.f;
	float AimingAimYaw = 0.f;
	FRotator LeanSpineRotation = FRotator::ZeroRotator;
	FVector LeanPelvisOffset = FVector::ZeroVector;
	FRotator AimSpineRotation = FRotator::ZeroRotator;
};

/** Works out where the upper body looks, leans and points the barrel, and how the hands hold the weapon. Worker thread only. */
struct FEvacUpperBodySolver
{
	/** Makes the next update snap to every value instead of easing to it. */
	void Restart();

	/**
	 * Call after the locomotion solver. bMotionMatching means that motion matching clips drive the legs, and these can bend the torso too
	 * far.
	 */
	void Update(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const FEvacUpperBodySet& Set,
		const FEvacLocomotionSolver& Locomotion, const bool bMotionMatching, const float DeltaSeconds);

	const FEvacUpperBodyPose& GetPose() const
	{
		return Pose;
	}

private:
	void UpdateAiming(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const bool bHasAimingPose,
		const float DeltaSeconds);

	/** Also updates the finger grip on a tool. */
	void UpdateHold(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const FEvacUpperBodySet& Set, const bool bCrouched,
		const float DeltaSeconds);

	void UpdateLeftHand(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const bool bJustDrawn, const float DeltaSeconds);

	/** RootYawOffset is how far the feet lag behind, degrees. */
	void UpdateAim(const FEvacAnimInputs& Inputs, const float RootYawOffset, const float DeltaSeconds);

	void UpdateLean(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds);

	/** Removes part of the bend that a motion matching clip gives the torso. */
	void UpdateStoop(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const bool bMayStoop, const float DeltaSeconds);

	void UpdateAimPoint(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const bool bJustDrawn, const float DeltaSeconds);

	FEvacUpperBodyPose Pose;
	bool bIsFirstUpdate = true;

	/** Current lean, from -1 (left) to 1 (right). */
	float LeanNow = 0.f;

	/** How much of a clip's bend is currently removed, degrees. */
	float StoopReliefNow = 0.f;

	/** The full rotation of the spine toward the aim point. AimSpineRotation is a third of it. */
	FQuat AimPointTurn = FQuat::Identity;

	/**
	 * How much of the aim the upper body follows, 0 to 1. It returns gradually after a get-up; otherwise the upper body would
	 * snap.
	 */
	float AimWeight = 1.f;
};
