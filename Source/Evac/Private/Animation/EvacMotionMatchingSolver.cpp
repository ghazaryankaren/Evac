#include "Animation/EvacMotionMatchingSolver.h"

#include "Animation/AnimNodeReference.h"
#include "Animation/EvacAnimInputs.h"
#include "Animation/EvacBodyAnimTuning.h"
#include "Animation/EvacLocomotionSolver.h"
#include "HAL/IConsoleManager.h"
#include "PoseSearch/MotionMatchingAnimNodeLibrary.h"
#include "PoseSearch/PoseSearchDatabase.h"
#include "PoseSearch/PoseSearchLibrary.h"

static TAutoConsoleVariable<int32> CVarEvacMotionMatching(TEXT("Evac.Anim.MotionMatching"), 1,
	TEXT("1: motion matching does the walking and running, and the animation layers do standing, turning in place and the air. ")
		TEXT("0: the animation layers do all of it."),
	ECVF_Default);

bool FEvacMotionMatchingSolver::HasClips() const
{
	return IsValid(MotionSet.Walk.Database);
}

void FEvacMotionMatchingSolver::Update(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning,
	const FEvacLocomotionSolver& Locomotion, const float DeltaSeconds)
{
	// Above this speed the character counts as moving, cm/s.
	constexpr float LeastMoveSpeed = 10.f;
	const bool bPushed = Locomotion.HasAcceleration();
	const bool bMoves = bPushed || Locomotion.GetLocalVelocity().SizeSquared2D() > FMath::Square(LeastMoveSpeed);
	StandingTime = bMoves ? 0.f : StandingTime + DeltaSeconds;
	GroundTime = Locomotion.IsOnGround() ? GroundTime + DeltaSeconds : 0.f;

	const bool bPossible = HasClips()
		&& CVarEvacMotionMatching.GetValueOnAnyThread() > 0
		&& Locomotion.IsOnGround()
		&& !Locomotion.IsBlocked()
		&& !Inputs.bDown
		&& !Inputs.bGettingUp
		&& Inputs.SeatPose == 0;
	const bool bFeetLag = FMath::Abs(Locomotion.GetRootYawOffset()) >= Tuning.TurnInPlaceAngle;
	if (!bPossible)
	{
		bActive = false;
	}
	else if (!bActive)
	{
		bActive = bPushed && GroundTime >= Tuning.MotionAfterLandingTime;
	}
	else if (StandingTime > Tuning.MotionSettleTime || (!bMoves && bFeetLag))
	{
		bActive = false;
	}
	PickClips(Inputs, Tuning, Locomotion);
}

void FEvacMotionMatchingSolver::PickClips(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning,
	const FEvacLocomotionSolver& Locomotion)
{
	// Lowest intended speed used for scaling the trajectory, cm/s, and the limits of the scale.
	constexpr float LeastIntendedSpeed = 60.f;
	constexpr float LeastStretch = 0.6f;
	constexpr float LongestStretch = 2.f;
	const bool bCrouched = Locomotion.IsCrouched();
	if (Locomotion.HasAcceleration())
	{
		MotionClips = MotionSet.Pick(Inputs.IntendedSpeed, bCrouched);
		// Use the speed of the clips in this direction. A single speed for all directions would match a run with the fast part of a turn.
		const FVector& LocalAcceleration = Locomotion.GetLocalAcceleration();
		const float InputAngle = FMath::RadiansToDegrees(FMath::Atan2(LocalAcceleration.Y, LocalAcceleration.X));
		const float ClipSpeed = MotionClips.GetSpeedToward(InputAngle);
		const float WantedStretch = ClipSpeed / FMath::Max(Inputs.IntendedSpeed, LeastIntendedSpeed);
		Stretch = ClipSpeed > 0.f ? FMath::Clamp(WantedStretch, LeastStretch, LongestStretch) : 1.f;
		// Half of the difference goes into the play rate. Stride warping makes up the rest with longer or shorter steps.
		PlayRate = FMath::InvSqrt(Stretch);
		return;
	}

	// A stop keeps the clips of the gait before it, unless the character crouches or stands up in the meantime.
	const bool bCrouchClips = IsValid(MotionClips.Database) && MotionClips.Database == MotionSet.Crouch.Database;
	if (bCrouched != bCrouchClips)
	{
		MotionClips = MotionSet.Pick(Locomotion.GetLocalVelocity().Size2D(), bCrouched);
	}
	PlayRate = Tuning.MotionStopRate;
}

void FEvacMotionMatchingSolver::SetUpSearch(const FAnimNodeReference& Node)
{
	EAnimNodeReferenceConversionResult Result = EAnimNodeReferenceConversionResult::Failed;
	const FMotionMatchingAnimNodeReference Motion = UMotionMatchingAnimNodeLibrary::ConvertToMotionMatchingNode(Node, Result);
	const bool bMotionNode = ensureMsgf(Result == EAnimNodeReferenceConversionResult::Succeeded,
		TEXT("Animation: SetUpSearch is bound to a node that is not a motion matching node"));
	UPoseSearchDatabase* Wanted = MotionClips.Database;
	if (bMotionNode && IsValid(Wanted))
	{
		UMotionMatchingAnimNodeLibrary::SetDatabaseToSearch(Motion, Wanted, EPoseSearchInterruptMode::InterruptOnDatabaseChange);
	}
}
