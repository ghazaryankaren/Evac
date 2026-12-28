#include "Animation/EvacAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "BlendSpacePlayerLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "PoseSearch/PoseSearchTrajectoryLibrary.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "SequencePlayerLibrary.h"

void UEvacAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	Gatherer.SetInstance(this);
	Locomotion.Restart();
	UpperBody.Restart();
	Overlay.Restart();
	RootYawOffset = 0.f;
}

void UEvacAnimInstance::NativeUpdateAnimation(const float DeltaSeconds)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacAnimInstance::NativeUpdateAnimation);
	Super::NativeUpdateAnimation(DeltaSeconds);
	Gatherer.Gather(DeltaSeconds, RestPose);
	if (Gatherer.GetInputs().bShowRestPose)
	{
		// Shown immediately, because the physics stopped in exactly this pose. Done here and not in the thread-safe update: that one runs
		// once per frame, and the body is often laid down after it, by a timer, so the body would stand up for that frame.
		Overlay.ShowRestPose();
		RestPoseAlpha = Overlay.GetPose().RestPoseAlpha;
	}
	UpdateTrajectory(DeltaSeconds);
}

namespace EvacAnimNodes
{
	/** Does nothing for a null sequence. */
	void PlaySequence(const FAnimNodeReference& Node, UAnimSequence* Sequence)
	{
		EAnimNodeReferenceConversionResult Result = EAnimNodeReferenceConversionResult::Failed;
		const FSequencePlayerReference Player = USequencePlayerLibrary::ConvertToSequencePlayer(Node, Result);
		const bool bPlayer = ensureMsgf(Result == EAnimNodeReferenceConversionResult::Succeeded,
			TEXT("Animation: a function for sequence players is bound to another kind of node"));
		if (bPlayer && IsValid(Sequence))
		{
			USequencePlayerLibrary::SetSequence(Player, Sequence);
		}
	}

	/** Does nothing for a null blend space. */
	void PlayBlendSpace(const FAnimNodeReference& Node, UBlendSpace* BlendSpace)
	{
		EAnimNodeReferenceConversionResult Result = EAnimNodeReferenceConversionResult::Failed;
		const FBlendSpacePlayerReference Player = UBlendSpacePlayerLibrary::ConvertToBlendSpacePlayer(Node, Result);
		const bool bPlayer = ensureMsgf(Result == EAnimNodeReferenceConversionResult::Succeeded,
			TEXT("Animation: a function for blend space players is bound to another kind of node"));
		if (bPlayer && IsValid(BlendSpace))
		{
			UBlendSpacePlayerLibrary::SetBlendSpace(Player, BlendSpace);
		}
	}
}

void UEvacAnimInstance::NativeThreadSafeUpdateAnimation(const float DeltaSeconds)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacAnimInstance::NativeThreadSafeUpdateAnimation);
	Super::NativeThreadSafeUpdateAnimation(DeltaSeconds);

	const FEvacAnimInputs& Inputs = Gatherer.GetInputs();
	if (!Inputs.bValid)
	{
		return;
	}

	Locomotion.Update(Inputs, Tuning, DeltaSeconds);
	MotionMatching.Update(Inputs, Tuning, Locomotion, DeltaSeconds);
	if (MotionMatching.HoldsFeet())
	{
		Locomotion.RequestRootYawOffsetMode(EEvacRootYawOffsetMode::Accumulate);
	}
	Locomotion.UpdateRootYawOffset(Tuning, DeltaSeconds);
	Overlay.Update(Inputs, Tuning, DeltaSeconds);

	FEvacUpperBodySet Set;
	Set.bHasAimingPose = IsValid(AimingIdle);
	Set.bHasHold = IsValid(HoldIdle);
	Set.bFirearm = bHoldIsFirearm;
	Set.bJustLinked = WereLayersJustRelinked();
	Set.bJustDrawn = WasWeaponJustDrawn();
	UpperBody.Update(Inputs, Tuning, Set, Locomotion, MotionMatching.IsActive(), DeltaSeconds);

	PublishToGraph();
}

void UEvacAnimInstance::PublishToGraph()
{
	DisplacementSpeed = Locomotion.GetDisplacementSpeed();
	LocalVelocityDirectionAngleWithOffset = Locomotion.GetVelocityAngle();
	RootYawOffset = Locomotion.GetRootYawOffset();
	bMotionMatching = MotionMatching.IsActive();
	MotionPlayRate = MotionMatching.GetPlayRate();
	// The motion matching clips cover every direction, so the legs need no warping.
	OrientationWarpingAngle = bMotionMatching ? 0.f : Locomotion.GetOrientationWarpingAngle();

	const FEvacUpperBodyPose& Upper = UpperBody.GetPose();
	AimingAlpha = Upper.AimingAlpha;
	HoldAlpha = Upper.HoldAlpha;
	GripAlpha = Upper.GripAlpha;
	LeftHandGripAlpha = Upper.LeftHandGripAlpha;
	LeftHandGripLocation = Upper.LeftHandGripLocation;
	LeftHandGripRotation = Upper.LeftHandGripRotation;
	AimPitch = Upper.AimPitch;
	AimYaw = Upper.AimYaw;
	AimingAimYaw = Upper.AimingAimYaw;
	LeanSpineRotation = Upper.LeanSpineRotation;
	LeanPelvisOffset = Upper.LeanPelvisOffset;
	AimSpineRotation = Upper.AimSpineRotation;

	const FEvacOverlayPose& Over = Overlay.GetPose();
	SeatPose = Over.SeatPose;
	Steering = Over.Steering;
	SteerIKAlpha = Over.SteerIKAlpha;
	SteerRightHand = Over.SteerRightHand;
	SteerLeftHand = Over.SteerLeftHand;
	CarryArmAlpha = Over.CarryArmAlpha;
	RightHandIKAlpha = Over.RightHandIKAlpha;
	RightHandIKLocation = Over.RightHandIKLocation;
	RightHandIKRotation = Over.RightHandIKRotation;
	LeftHandIKAlpha = Over.LeftHandIKAlpha;
	LeftHandIKLocation = Over.LeftHandIKLocation;
	PushHandsAlpha = Over.PushHandsAlpha;
	PushLeftHandRotation = Over.PushLeftHandRotation;
	HandsSpineRotation = Over.HandsSpineRotation;
	FootPlacementAlpha = Over.FootPlacementAlpha;
	RestPoseAlpha = Over.RestPoseAlpha;
}

void UEvacAnimInstance::UpdateTrajectory(const float DeltaSeconds)
{
	const FEvacAnimInputs& Inputs = Gatherer.GetInputs();
	if (!Inputs.bValid || !MotionMatching.HasClips())
	{
		return;
	}
	static const FPoseSearchTrajectoryData Settings;
	UPoseSearchTrajectoryLibrary::PoseSearchGenerateTransformTrajectory(this, Settings, DeltaSeconds, PlainTrajectory, TrajectoryYaw,
		MotionTrajectory, /*InHistorySamplingInterval=*/0.04f, /*InTrajectoryHistoryCount=*/10,
		/*InPredictionSamplingInterval=*/0.1f, /*InTrajectoryPredictionCount=*/12);
	const FVector Here = GetSkelMeshComponent()->GetComponentLocation();
	for (FTransformTrajectorySample& Sample : MotionTrajectory.Samples)
	{
		Sample.Position = Here + (Sample.Position - Here) * MotionMatching.GetStretch();
	}
}

void UEvacAnimInstance::UpdateMotionMatching(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	MotionMatching.SetUpSearch(Node);
}

void UEvacAnimInstance::UpdateHoldIdle(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	EvacAnimNodes::PlaySequence(Node, HoldIdle);
}

void UEvacAnimInstance::UpdateAimingIdle(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	EvacAnimNodes::PlaySequence(Node, AimingIdle);
}

void UEvacAnimInstance::UpdateAimingAimOffset(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	EvacAnimNodes::PlayBlendSpace(Node, AimingAimOffsetBlendSpace);
}

void UEvacAnimInstance::UpdateHipAimOffset(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	EvacAnimNodes::PlayBlendSpace(Node, AimOffsetBlendSpace);
}

void UEvacAnimInstance::ApplyTurnYawCurve()
{
	Locomotion.ApplyTurnYawCurve(GetCurveValue(Tuning.TurnYawWeightCurveName), GetCurveValue(Tuning.RemainingTurnYawCurveName));
	// The graph is being updated right now, so the value it reads has to change immediately.
	RootYawOffset = Locomotion.GetRootYawOffset();
}

bool UEvacAnimInstance::ShouldStart() const
{
	return Locomotion.IsOnGround() && Locomotion.HasAcceleration();
}

bool UEvacAnimInstance::ShouldStop() const
{
	return Locomotion.IsOnGround() && !Locomotion.HasAcceleration();
}

bool UEvacAnimInstance::ShouldPivot() const
{
	return Locomotion.ShouldPivot();
}

bool UEvacAnimInstance::ShouldEnterCycle() const
{
	return Locomotion.ShouldEnterCycle(Tuning);
}

bool UEvacAnimInstance::ShouldTurnInPlace() const
{
	return Locomotion.ShouldTurnInPlace(Tuning);
}

bool UEvacAnimInstance::ShouldJump() const
{
	return Locomotion.IsJumping();
}

bool UEvacAnimInstance::ShouldFall() const
{
	return Locomotion.IsFalling();
}

bool UEvacAnimInstance::IsNearJumpApex() const
{
	return Locomotion.IsNearJumpApex(Tuning);
}

bool UEvacAnimInstance::ShouldLand() const
{
	return Locomotion.ShouldLand(Tuning);
}

bool UEvacAnimInstance::IsStateAnimationFinished() const
{
	return Locomotion.IsStateAnimationFinished(Tuning);
}

bool UEvacAnimInstance::ShouldLeavePivot() const
{
	return Locomotion.ShouldLeavePivot();
}

bool UEvacAnimInstance::ShouldMoveAfterLanding() const
{
	return ShouldStart();
}

bool UEvacAnimInstance::ShouldFinishLanding() const
{
	return ShouldStop() && IsStateAnimationFinished();
}
