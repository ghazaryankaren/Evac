#include "Animation/EvacUpperBodySolver.h"

#include "Animation/EvacAnimInputs.h"
#include "Animation/EvacBodyAnimTuning.h"
#include "Animation/EvacLocomotionSolver.h"

void FEvacUpperBodySolver::Restart()
{
	bIsFirstUpdate = true;
}

void FEvacUpperBodySolver::Update(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const FEvacUpperBodySet& Set,
	const FEvacLocomotionSolver& Locomotion, const bool bMotionMatching, const float DeltaSeconds)
{
	const bool bCrouched = Locomotion.IsCrouched();
	UpdateAiming(Inputs, Tuning, Set.bHasAimingPose, DeltaSeconds);
	UpdateHold(Inputs, Tuning, Set, bCrouched, DeltaSeconds);
	UpdateLeftHand(Inputs, Tuning, Set.bJustDrawn, DeltaSeconds);
	UpdateAim(Inputs, Locomotion.GetRootYawOffset(), DeltaSeconds);
	UpdateLean(Inputs, Tuning, DeltaSeconds);

	const bool bFirearmSet = Set.bHasHold && Set.bFirearm;
	UpdateStoop(Inputs, Tuning, bMotionMatching && !bIsFirstUpdate && !bCrouched && !bFirearmSet, DeltaSeconds);
	const FQuat LeanTurn(FVector::YAxisVector, FMath::DegreesToRadians(-Tuning.LeanAngle * LeanNow));
	const FQuat ReliefTurn(FVector::XAxisVector, FMath::DegreesToRadians(StoopReliefNow));
	Pose.LeanSpineRotation = (LeanTurn * ReliefTurn).Rotator();

	UpdateAimPoint(Inputs, Tuning, Set.bJustDrawn, DeltaSeconds);
	bIsFirstUpdate = false;
}

void FEvacUpperBodySolver::UpdateAiming(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const bool bHasAimingPose,
	const float DeltaSeconds)
{
	// Only sets with an aiming pose raise the weapon.
	const bool bAims = Inputs.bAiming && bHasAimingPose && Inputs.SeatPose == 0;
	const float Target = bAims ? 1.f : 0.f;
	Pose.AimingAlpha = bIsFirstUpdate ? Target : FMath::FInterpTo(Pose.AimingAlpha, Target, DeltaSeconds, Tuning.AimingBlendSpeed);
}

void FEvacUpperBodySolver::UpdateHold(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const FEvacUpperBodySet& Set,
	const bool bCrouched, const float DeltaSeconds)
{
	const bool bAtOnce = bIsFirstUpdate || Set.bJustLinked;
	const bool bHasHold = Set.bHasHold && Inputs.SeatPose == 0;
	const bool bHoldsFirearm = bHasHold && Set.bFirearm && bCrouched;
	const float Hold = bHoldsFirearm ? 1.f : 0.f;
	Pose.HoldAlpha = bAtOnce ? Hold : FMath::FInterpTo(Pose.HoldAlpha, Hold, DeltaSeconds, Tuning.AimingBlendSpeed);
	const bool bGripsTool = bHasHold && !Set.bFirearm && Inputs.bToolInHand;
	const float Grip = bGripsTool ? 1.f : 0.f;
	Pose.GripAlpha = bAtOnce ? Grip : FMath::FInterpTo(Pose.GripAlpha, Grip, DeltaSeconds, Tuning.AimingBlendSpeed);
}

void FEvacUpperBodySolver::UpdateLeftHand(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const bool bJustDrawn,
	const float DeltaSeconds)
{
	const bool bHold = Inputs.bLeftHandGrip
		&& !Inputs.bDown
		&& !Inputs.bGettingUp
		&& !Inputs.bCarryingGasCan
		&& Inputs.SeatPose == 0;
	const float Target = bHold ? 1.f : 0.f;
	const bool bAtOnce = bIsFirstUpdate || bJustDrawn;
	const float Eased = FMath::FInterpTo(Pose.LeftHandGripAlpha, Target, DeltaSeconds, Tuning.LeftHandGripBlendSpeed);
	Pose.LeftHandGripAlpha = bAtOnce ? Target : Eased;
	if (bHold)
	{
		// Not cleared afterward, so that the hand leaves the weapon from where it was holding it.
		Pose.LeftHandGripLocation = Inputs.LeftHandGrip.GetLocation();
		Pose.LeftHandGripRotation = Inputs.LeftHandGrip.Rotator();
	}
}

void FEvacUpperBodySolver::UpdateAim(const FEvacAnimInputs& Inputs, const float RootYawOffset, const float DeltaSeconds)
{
	// How fast the aim returns after a get-up: change of the weight per second.
	constexpr float AimReturnSpeed = 2.5f;
	if (Inputs.bDown || Inputs.bGettingUp)
	{
		// Otherwise the aim offset would twist the body on the ground toward the camera.
		AimWeight = 0.f;
		Pose.AimPitch = 0.f;
		Pose.AimYaw = 0.f;
		Pose.AimingAimYaw = 0.f;
		return;
	}
	AimWeight = bIsFirstUpdate ? 1.f : FMath::FInterpConstantTo(AimWeight, 1.f, DeltaSeconds, AimReturnSpeed);
	const float Weight = FMath::SmoothStep(0.f, 1.f, AimWeight) * Inputs.AimShare;
	const FRotator AimDelta = (Inputs.AimRotation - Inputs.Rotation).GetNormalized();
	Pose.AimPitch = AimDelta.Pitch * Weight;
	// The upper body turns opposite to the root yaw offset of the lower body, so that it keeps facing the aim direction.
	Pose.AimYaw = FRotator::NormalizeAxis(AimDelta.Yaw - RootYawOffset) * Weight;
	Pose.AimingAimYaw = AimDelta.Yaw * Weight;
}

void FEvacUpperBodySolver::UpdateLean(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const float DeltaSeconds)
{
	const bool bOnTheGround = Inputs.bDown || Inputs.bGettingUp;
	const float Wanted = bOnTheGround ? 0.f : static_cast<float>(Inputs.Lean);
	LeanNow = bIsFirstUpdate ? Wanted : FMath::FInterpTo(LeanNow, Wanted, DeltaSeconds, Tuning.LeanSpeed);
	// The body component faces +Y and its right is -X, so a lean to the right is a negative rotation about +Y.
	Pose.LeanPelvisOffset = FVector(-Tuning.LeanPelvisShift * LeanNow, 0.f, 0.f);
}

void FEvacUpperBodySolver::UpdateStoop(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const bool bMayStoop,
	const float DeltaSeconds)
{
	// Some start clips bend the body almost horizontal. Part of the bend beyond the limit is removed at the lower back.
	const float Stoop = Inputs.Stoop + StoopReliefNow;
	const float Relief = bMayStoop ? FMath::Max(0.f, Stoop - Tuning.StoopLimit) * Tuning.StoopShare : 0.f;
	StoopReliefNow = FMath::FInterpTo(StoopReliefNow, Relief, DeltaSeconds, Tuning.StoopSpeed);
}

void FEvacUpperBodySolver::UpdateAimPoint(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const bool bJustDrawn,
	const float DeltaSeconds)
{
	// Three spine bones share the rotation equally.
	constexpr float BoneShare = 1.f / 3.f;
	// The measured barrel includes last frame's rotation. Without it, the barrel points where the aim offset puts it, and the
	// wanted rotation goes from there to the aim point. It is computed from scratch every frame, so errors do not accumulate.
	FQuat Wanted = FQuat::Identity;
	if (Inputs.bAimAtPoint)
	{
		const FVector Plain = AimPointTurn.UnrotateVector(Inputs.Barrel);
		Wanted = FQuat::FindBetweenNormals(Plain, Inputs.BarrelWanted);
		FVector Axis;
		double Angle = 0.0;
		Wanted.ToAxisAndAngle(Axis, Angle);
		Wanted = FQuat(Axis, FMath::Min(Angle, FMath::DegreesToRadians(Tuning.MaxAimPointTurn)));
	}
	// After a weapon switch, the old rotation belongs to the pose of the previous weapon.
	const bool bAtOnce = bIsFirstUpdate || bJustDrawn;
	AimPointTurn = bAtOnce ? FQuat::Identity : FMath::QInterpTo(AimPointTurn, Wanted, DeltaSeconds, Tuning.AimPointSpeed);
	Pose.AimSpineRotation = FQuat::Slerp(FQuat::Identity, AimPointTurn, BoneShare).Rotator();
}
