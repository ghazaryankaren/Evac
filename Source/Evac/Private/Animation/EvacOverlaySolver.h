#pragma once

#include "CoreMinimal.h"

struct FEvacAnimInputs;
struct FEvacBodyAnimTuning;

/** Each value is described at the field of UEvacAnimInstance with the same name. */
struct FEvacOverlayPose
{
	int32 SeatPose = 0;
	float Steering = 0.f;
	float SteerIKAlpha = 0.f;
	FVector SteerRightHand = FVector::ZeroVector;
	FVector SteerLeftHand = FVector::ZeroVector;
	float CarryArmAlpha = 0.f;
	float RightHandIKAlpha = 0.f;
	FVector RightHandIKLocation = FVector::ZeroVector;
	FRotator RightHandIKRotation = FRotator::ZeroRotator;
	float LeftHandIKAlpha = 0.f;
	FVector LeftHandIKLocation = FVector::ZeroVector;
	float PushHandsAlpha = 0.f;
	FRotator PushLeftHandRotation = FRotator::ZeroRotator;
	FRotator HandsSpineRotation = FRotator::ZeroRotator;
	float FootPlacementAlpha = 1.f;
	float RestPoseAlpha = 0.f;
};

/** Works out what is layered over the locomotion: the vehicle seat, the hands on objects, the feet on the ground and the rest pose. */
struct FEvacOverlaySolver
{
	/** Makes the next update snap to every value instead of easing to it. */
	void Restart();

	/** Worker thread. */
	void Update(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds);

	/** Shows the rest pose at full weight immediately. Call on the game thread, between two updates of the worker thread. */
	void ShowRestPose()
	{
		Pose.RestPoseAlpha = 1.f;
	}

	const FEvacOverlayPose& GetPose() const
	{
		return Pose;
	}

private:
	void UpdateSeat(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds);

	/** Updates the gas can and whatever the hand IK is used for. */
	void UpdateHands(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds);

	void UpdateFeet(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds);
	void UpdateRestPose(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds);

	FEvacOverlayPose Pose;
	bool bIsFirstUpdate = true;
};
