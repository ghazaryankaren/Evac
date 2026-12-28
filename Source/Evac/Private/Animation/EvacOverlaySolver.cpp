#include "Animation/EvacOverlaySolver.h"

#include "Animation/EvacAnimInputs.h"
#include "Animation/EvacBodyAnimTuning.h"

void FEvacOverlaySolver::Restart()
{
	bIsFirstUpdate = true;
}

void FEvacOverlaySolver::Update(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds)
{
	UpdateSeat(Inputs, Tuning, DeltaSeconds);
	UpdateHands(Inputs, Tuning, DeltaSeconds);
	UpdateFeet(Inputs, Tuning, DeltaSeconds);
	UpdateRestPose(Inputs, Tuning, DeltaSeconds);
	bIsFirstUpdate = false;
}

void FEvacOverlaySolver::UpdateSeat(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds)
{
	Pose.SeatPose = Inputs.SeatPose;
	Pose.Steering = FMath::Clamp(Inputs.Steering, -1.f, 1.f);
	// The positions follow the vehicle immediately; only the weight is eased.
	if (Inputs.bHandsOnRim)
	{
		Pose.SteerRightHand = Inputs.SteerRightHand;
		Pose.SteerLeftHand = Inputs.SteerLeftHand;
	}
	const float Target = Inputs.bHandsOnRim ? 1.f : 0.f;
	Pose.SteerIKAlpha = bIsFirstUpdate ? Target : FMath::FInterpTo(Pose.SteerIKAlpha, Target, DeltaSeconds, Tuning.SteerIKBlendSpeed);
}

void FEvacOverlaySolver::UpdateHands(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds)
{
	const bool bCarries = Inputs.bCarryingGasCan && Inputs.SeatPose == 0;
	const float Target = bCarries ? 1.f : 0.f;
	Pose.CarryArmAlpha = bIsFirstUpdate ? Target : FMath::FInterpTo(Pose.CarryArmAlpha, Target, DeltaSeconds, Tuning.CarryArmBlendSpeed);

	Pose.RightHandIKAlpha = Inputs.RightHandIKAlpha;
	Pose.RightHandIKLocation = Inputs.RightHandIKLocation;
	Pose.RightHandIKRotation = Inputs.RightHandIKRotation;
	Pose.LeftHandIKAlpha = Inputs.LeftHandIKAlpha;
	Pose.LeftHandIKLocation = Inputs.LeftHandIKLocation;
	Pose.PushHandsAlpha = Inputs.PushHandsAlpha;
	Pose.PushLeftHandRotation = Inputs.PushLeftHandRotation;
	// Forward is +Y of the body component, so a negative rotation about its X axis leans the spine forward.
	Pose.HandsSpineRotation = FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-Inputs.HandsLean)).Rotator();
}

void FEvacOverlaySolver::UpdateFeet(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds)
{
	const bool bOnTheGround = Inputs.bDown || Inputs.bGettingUp;
	const float Target = bOnTheGround ? 0.f : 1.f;
	const float Eased = FMath::FInterpTo(Pose.FootPlacementAlpha, Target, DeltaSeconds, Tuning.CarryArmBlendSpeed);
	Pose.FootPlacementAlpha = bIsFirstUpdate ? Target : Eased;
}

void FEvacOverlaySolver::UpdateRestPose(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds)
{
	if (Inputs.bShowRestPose)
	{
		return;
	}
	// Below this weight the pose is dropped entirely.
	constexpr float LeastAlpha = 0.01f;
	// Without a get-up, such as at a checkpoint, drop the pose immediately. Otherwise the body would rise by itself.
	const float Eased = FMath::FInterpTo(Pose.RestPoseAlpha, 0.f, DeltaSeconds, Tuning.RestPoseBlendOutSpeed);
	const bool bFading = Inputs.bGettingUp && Eased >= LeastAlpha;
	Pose.RestPoseAlpha = bFading ? Eased : 0.f;
}
