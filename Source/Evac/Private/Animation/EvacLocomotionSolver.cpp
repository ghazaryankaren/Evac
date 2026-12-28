#include "Animation/EvacLocomotionSolver.h"

#include "AnimCharacterMovementLibrary.h"
#include "Animation/EvacAnimInputs.h"
#include "Animation/EvacBodyAnimTuning.h"

void FEvacLocomotionSolver::Restart()
{
	bHasLocation = false;
	RootYawOffset = 0.f;
}

void FEvacLocomotionSolver::Update(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds)
{
	UpdateLocation(Inputs, DeltaSeconds);
	UpdateBlocked(Inputs, DeltaSeconds);
	UpdateVelocity(Inputs, Tuning);
	UpdateAcceleration(Inputs, Tuning);
	UpdateState(Inputs);
	UpdateGait(Inputs, Tuning);
	UpdatePredictions(Inputs);
}

void FEvacLocomotionSolver::UpdateLocation(const FEvacAnimInputs& Inputs, const float DeltaSeconds)
{
	if (bHasLocation)
	{
		DisplacementSinceLastUpdate = FVector::Dist2D(Inputs.Location, WorldLocation);
		YawDeltaSinceLastUpdate = FRotator::NormalizeAxis(Inputs.Rotation.Yaw - WorldRotation.Yaw);
	}
	else
	{
		DisplacementSinceLastUpdate = 0.f;
		YawDeltaSinceLastUpdate = 0.f;
	}

	const bool bValidDelta = DeltaSeconds > UE_KINDA_SMALL_NUMBER;
	DisplacementSpeed = bValidDelta ? DisplacementSinceLastUpdate / DeltaSeconds : 0.f;

	WorldLocation = Inputs.Location;
	WorldRotation = Inputs.Rotation;
	bHasLocation = true;
}

void FEvacLocomotionSolver::UpdateBlocked(const FEvacAnimInputs& Inputs, const float DeltaSeconds)
{
	// Measured by the actual distance covered, because path following keeps its velocity even against a closed door. The
	// character is blocked below the first speed and free again above the second, cm/s.
	constexpr float StandingSpeed = 25.f;
	constexpr float MovingSpeed = 60.f;
	// Starting from a standstill takes up to this long and does not count as being blocked, s.
	constexpr float Delay = 0.2f;
	const bool bPushing = !Inputs.Acceleration.IsNearlyZero(1.f) && Inputs.bIsMovingOnGround;
	if (!bPushing || DisplacementSpeed > (bBlocked ? MovingSpeed : StandingSpeed))
	{
		BlockedTime = 0.f;
		bBlocked = false;
		return;
	}
	BlockedTime += DeltaSeconds;
	bBlocked = BlockedTime > Delay;
}

void FEvacLocomotionSolver::UpdateVelocity(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning)
{
	const bool bWasMoving = bHasVelocity;

	const FVector WorldVelocity2D = bBlocked ? FVector::ZeroVector : FVector(Inputs.Velocity.X, Inputs.Velocity.Y, 0.f);
	LocalVelocity2D = WorldRotation.UnrotateVector(WorldVelocity2D);
	bHasVelocity = LocalVelocity2D.SizeSquared2D() > UE_KINDA_SMALL_NUMBER;

	if (!bHasVelocity)
	{
		// Keep the last direction, because the stop and the idle need to know where the character was going. Reset the warping
		// angle, or the legs of a standing character would stay twisted.
		OrientationWarpingAngle = 0.f;
		return;
	}

	const float VelocityAngle = FMath::RadiansToDegrees(FMath::Atan2(LocalVelocity2D.Y, LocalVelocity2D.X));
	LocalVelocityDirectionAngleWithOffset = FRotator::NormalizeAxis(VelocityAngle - RootYawOffset);
	LocalVelocityDirection = UE::Evac::Anim::SelectCardinalDirection(LocalVelocityDirectionAngleWithOffset,
		Tuning.CardinalDirectionDeadZone, LocalVelocityDirection, /*bKeepCurrent=*/bWasMoving);

	OrientationWarpingAngle = FMath::FindDeltaAngleDegrees(UE::Evac::Anim::GetCardinalAngle(LocalVelocityDirection),
		LocalVelocityDirectionAngleWithOffset);
}

void FEvacLocomotionSolver::UpdateAcceleration(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning)
{
	const FVector WorldAcceleration2D = bBlocked ? FVector::ZeroVector : FVector(Inputs.Acceleration.X, Inputs.Acceleration.Y, 0.f);
	LocalAcceleration2D = WorldRotation.UnrotateVector(WorldAcceleration2D);
	bHasAcceleration = LocalAcceleration2D.SizeSquared2D() > UE_KINDA_SMALL_NUMBER;

	if (bHasAcceleration && bHasVelocity)
	{
		// Pivot animations are named after the direction the character came from, which is the opposite of the current input.
		const float AccelerationAngle = FMath::RadiansToDegrees(FMath::Atan2(LocalAcceleration2D.Y, LocalAcceleration2D.X));
		const float AngleWithOffset = FRotator::NormalizeAxis(AccelerationAngle - RootYawOffset);
		const EEvacCardinalDirection InputDirection = UE::Evac::Anim::SelectCardinalDirection(AngleWithOffset,
			Tuning.CardinalDirectionDeadZone, EEvacCardinalDirection::Forward, /*bKeepCurrent=*/false);
		PivotCardinalDirection = UE::Evac::Anim::GetOppositeDirection(InputDirection);
	}
}

void FEvacLocomotionSolver::UpdateState(const FEvacAnimInputs& Inputs)
{
	bIsOnGround = Inputs.bIsMovingOnGround;
	bCrouched = Inputs.bCrouched && !Inputs.bDown && !Inputs.bGettingUp;
	bIsJumping = Inputs.bIsFalling && Inputs.Velocity.Z > 0.f;
	bIsFalling = Inputs.bIsFalling && !bIsJumping;

	const bool bRisesAgainstGravity = bIsJumping && Inputs.GravityZ < 0.f;
	TimeToJumpApex = bRisesAgainstGravity ? Inputs.Velocity.Z / -Inputs.GravityZ : 0.f;
	GroundDistance = Inputs.GroundDistance;
}

void FEvacLocomotionSolver::UpdateGait(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning)
{
	// In a walk zone, these shares of the run speed separate walking from running. There are two of them so that the gait does
	// not flicker.
	constexpr float WalkToRunShare = 0.72f;
	constexpr float RunToWalkShare = 0.6f;
	if (bCrouched)
	{
		Gait = EEvacGait::Crouch;
		return;
	}
	if (Gait == EEvacGait::Crouch)
	{
		// After a crouch, start with a walk until the input or the speed calls for more.
		Gait = EEvacGait::Walk;
	}

	// The amount of input decides between walk and run. Without input the gait stays the same, so a stop plays in the gait of the
	// movement before it.
	if (bHasAcceleration && Inputs.MaxAcceleration > UE_KINDA_SMALL_NUMBER)
	{
		const float InputStrength = LocalAcceleration2D.Size2D() / Inputs.MaxAcceleration;
		Gait = InputStrength < Tuning.WalkInputThreshold ? EEvacGait::Walk : EEvacGait::Run;
	}

	// Detect a sprint by speed, because other clients do not know about the sprint request.
	const float Speed = LocalVelocity2D.Size2D();
	if (Inputs.bInWalkZone)
	{
		// Here full input walks and the sprint button runs, so only the speed tells the two apart.
		const float Split = Inputs.RunSpeed * (Gait == EEvacGait::Walk ? WalkToRunShare : RunToWalkShare);
		Gait = Speed > Split ? EEvacGait::Run : EEvacGait::Walk;
		return;
	}
	if (Gait != EEvacGait::Walk)
	{
		Gait = Speed > Inputs.RunSpeed + Tuning.SprintSpeedMargin ? EEvacGait::Sprint : EEvacGait::Run;
	}
}

void FEvacLocomotionSolver::UpdatePredictions(const FEvacAnimInputs& Inputs)
{
	const FVector WorldVelocity2D(Inputs.Velocity.X, Inputs.Velocity.Y, 0.f);

	DistanceToStop = 0.f;
	if (bIsOnGround && bHasVelocity && !bHasAcceleration)
	{
		const FVector StopOffset = UAnimCharacterMovementLibrary::PredictGroundMovementStopLocation(WorldVelocity2D,
			Inputs.bUseSeparateBrakingFriction, Inputs.BrakingFriction, Inputs.GroundFriction,
			Inputs.BrakingFrictionFactor, Inputs.BrakingDecelerationWalking);
		DistanceToStop = StopOffset.Size2D();
	}

	DistanceToPivot = 0.f;
	bIsMovingTowardPivot = false;
	if (bIsOnGround && bHasVelocity && bHasAcceleration)
	{
		const FVector WorldAcceleration2D(Inputs.Acceleration.X, Inputs.Acceleration.Y, 0.f);
		bIsMovingTowardPivot = FVector::DotProduct(WorldVelocity2D, WorldAcceleration2D) < 0.f;
		if (bIsMovingTowardPivot)
		{
			const FVector PivotOffset = UAnimCharacterMovementLibrary::PredictGroundMovementPivotLocation(WorldAcceleration2D,
				WorldVelocity2D, Inputs.GroundFriction);
			DistanceToPivot = PivotOffset.Size2D();
		}
	}
}

void FEvacLocomotionSolver::RequestRootYawOffsetMode(const EEvacRootYawOffsetMode Mode)
{
	RequestedRootYawOffsetMode = Mode;
}

void FEvacLocomotionSolver::UpdateRootYawOffset(const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds)
{
	const EEvacRootYawOffsetMode Mode = RequestedRootYawOffsetMode;
	RequestedRootYawOffsetMode = EEvacRootYawOffsetMode::BlendOut;

	switch (Mode)
	{
	case EEvacRootYawOffsetMode::Accumulate:
		// Turning the lower body back by the capsule's rotation keeps the feet in place.
		RootYawOffset = FMath::Clamp(FRotator::NormalizeAxis(RootYawOffset - YawDeltaSinceLastUpdate), -Tuning.RootYawOffsetLimit,
			Tuning.RootYawOffsetLimit);
		break;
	case EEvacRootYawOffsetMode::BlendOut:
		RootYawOffset = FMath::FInterpTo(RootYawOffset, 0.f, DeltaSeconds, Tuning.RootYawOffsetBlendOutSpeed);
		break;
	case EEvacRootYawOffsetMode::Hold:
		break;
	default:
		break;
	}
}

void FEvacLocomotionSolver::BeginTurnInPlace()
{
	bHasPreviousRemainingTurnYaw = false;
	bTurnCurveFinished = false;
}

void FEvacLocomotionSolver::ApplyTurnYawCurve(const float Weight, const float WeightedTurnYaw)
{
	if (FMath::IsNearlyZero(Weight))
	{
		// Curves come from the previous frame's pose. If the turn has not shown its curve yet, 0 only means that the animation
		// has not been evaluated. After that, 0 means that the turn is done.
		if (bHasPreviousRemainingTurnYaw)
		{
			bTurnCurveFinished = true;
		}
		bHasPreviousRemainingTurnYaw = false;
		return;
	}

	bTurnCurveFinished = false;

	// The curve is blended with other animations, and so is the weight curve. Dividing by the weight gives the value of the turn
	// animation alone.
	const float RemainingTurnYaw = WeightedTurnYaw / Weight;
	if (bHasPreviousRemainingTurnYaw)
	{
		const float TurnedSinceLastUpdate = RemainingTurnYaw - PreviousRemainingTurnYaw;
		RootYawOffset -= TurnedSinceLastUpdate;
	}
	PreviousRemainingTurnYaw = RemainingTurnYaw;
	bHasPreviousRemainingTurnYaw = true;
}

void FEvacLocomotionSolver::SetStartAnimationProgress(const float NormalizedTime, const EEvacCardinalDirection InStartDirection)
{
	StartAnimationProgress = NormalizedTime;
	StartDirection = InStartDirection;
}

void FEvacLocomotionSolver::SetStateAnimationProgress(const float NormalizedTime)
{
	StateAnimationProgress = NormalizedTime;
}

double FEvacLocomotionSolver::GetInputAlongVelocity() const
{
	return FVector::DotProduct(LocalVelocity2D.GetSafeNormal2D(), LocalAcceleration2D.GetSafeNormal2D());
}

bool FEvacLocomotionSolver::ShouldPivot() const
{
	// The input must point well behind the movement, not just to the side.
	return bIsOnGround && bHasAcceleration && bHasVelocity && GetInputAlongVelocity() < -0.5;
}

bool FEvacLocomotionSolver::ShouldLeavePivot() const
{
	return bHasAcceleration && bHasVelocity && GetInputAlongVelocity() > 0.5;
}

bool FEvacLocomotionSolver::ShouldEnterCycle(const FEvacBodyAnimTuning& Tuning) const
{
	return StartAnimationProgress >= Tuning.StartToCycleProgress || StartDirection != LocalVelocityDirection;
}

bool FEvacLocomotionSolver::ShouldTurnInPlace(const FEvacBodyAnimTuning& Tuning) const
{
	return bIsOnGround && !bHasAcceleration && FMath::Abs(RootYawOffset) >= Tuning.TurnInPlaceAngle;
}

bool FEvacLocomotionSolver::IsTurnCurveFinished() const
{
	return bTurnCurveFinished;
}

bool FEvacLocomotionSolver::IsNearJumpApex(const FEvacBodyAnimTuning& Tuning) const
{
	return !bIsJumping || TimeToJumpApex <= Tuning.JumpApexLeadTime;
}

bool FEvacLocomotionSolver::ShouldLand(const FEvacBodyAnimTuning& Tuning) const
{
	// Being on the ground counts too: a character moved from a fall to a checkpoint never approaches the ground by falling.
	return bIsOnGround || (bIsFalling && GroundDistance <= Tuning.LandingDistance);
}

bool FEvacLocomotionSolver::IsStateAnimationFinished(const FEvacBodyAnimTuning& Tuning) const
{
	return StateAnimationProgress >= Tuning.StateAnimationFinishedProgress;
}
