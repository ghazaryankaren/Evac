#include "Animation/EvacLocomotionLayers.h"

#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Animation/EvacAnimInstance.h"
#include "AnimDistanceMatchingLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "SequenceEvaluatorLibrary.h"
#include "SequencePlayerLibrary.h"

namespace EvacLocomotionLayers
{
	bool ToEvaluator(const FAnimNodeReference& InNode, FSequenceEvaluatorReference& OutEvaluator)
	{
		EAnimNodeReferenceConversionResult Result = EAnimNodeReferenceConversionResult::Failed;
		OutEvaluator = USequenceEvaluatorLibrary::ConvertToSequenceEvaluator(InNode, Result);
		return Result == EAnimNodeReferenceConversionResult::Succeeded;
	}

	bool ToPlayer(const FAnimNodeReference& InNode, FSequencePlayerReference& OutPlayer)
	{
		EAnimNodeReferenceConversionResult Result = EAnimNodeReferenceConversionResult::Failed;
		OutPlayer = USequencePlayerLibrary::ConvertToSequencePlayer(InNode, Result);
		return Result == EAnimNodeReferenceConversionResult::Succeeded;
	}

	/** Like ToEvaluator, for the functions of nodes that have to be sequence evaluators. */
	bool GetEvaluator(const FAnimNodeReference& Node, FSequenceEvaluatorReference& OutEvaluator)
	{
		return ensureMsgf(ToEvaluator(Node, OutEvaluator),
			TEXT("Animation: a function for sequence evaluators is bound to another kind of node"));
	}

	/** Like ToPlayer, for the functions of nodes that have to be sequence players. */
	bool GetPlayer(const FAnimNodeReference& Node, FSequencePlayerReference& OutPlayer)
	{
		return ensureMsgf(ToPlayer(Node, OutPlayer), TEXT("Animation: a function for sequence players is bound to another kind of node"));
	}

	/** Returns 0 to 1, or -1 for a node that is neither a sequence player nor an evaluator. */
	float GetNormalizedTime(const FAnimNodeReference& Node)
	{
		const UAnimSequenceBase* Sequence = nullptr;
		float Time = 0.f;

		FSequenceEvaluatorReference Evaluator;
		FSequencePlayerReference Player;
		if (ToEvaluator(Node, Evaluator))
		{
			Sequence = USequenceEvaluatorLibrary::GetSequence(Evaluator);
			Time = USequenceEvaluatorLibrary::GetAccumulatedTime(Evaluator);
		}
		else if (ToPlayer(Node, Player))
		{
			Sequence = USequencePlayerLibrary::GetSequencePure(Player);
			Time = USequencePlayerLibrary::GetAccumulatedTime(Player);
		}
		else
		{
			return -1.f;
		}

		const float Length = IsValid(Sequence) ? Sequence->GetPlayLength() : 0.f;
		return Length > 0.f ? FMath::Clamp(Time / Length, 0.f, 1.f) : 1.f;
	}

	void HoldLastFrame(const FSequenceEvaluatorReference& Evaluator)
	{
		// Time of the frame to show, as a share of the animation's length.
		constexpr float SettledShare = 0.98f;
		const UAnimSequenceBase* Sequence = USequenceEvaluatorLibrary::GetSequence(Evaluator);
		USequenceEvaluatorLibrary::SetExplicitTime(Evaluator, IsValid(Sequence) ? Sequence->GetPlayLength() * SettledShare : 0.f);
	}
}

void UEvacLocomotionLayers::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	// A linked layer runs inside the body's animation instance.
	const USkeletalMeshComponent* Mesh = GetOwningComponent();
	Body = IsValid(Mesh) ? Cast<UEvacAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
	if (IsValid(Body))
	{
		Body->SetAimOffset(AimOffset);
		Body->SetAimingPoses(AimingIdle, AimingAimOffset);
		// Only firearm sets have an aiming pose.
		Body->SetHoldPose(Idle, /*bInFirearm=*/IsValid(AimingIdle));
		Body->SetMotionSet(Motion);
	}
}

void UEvacLocomotionLayers::ResetStateProgress(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	if (IsValid(Body))
	{
		Body->GetLocomotion().SetStateAnimationProgress(0.f);
	}
}

void UEvacLocomotionLayers::TrackStateProgress(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	const float Progress = EvacLocomotionLayers::GetNormalizedTime(Node);
	if (IsValid(Body) && Progress >= 0.f)
	{
		Body->GetLocomotion().SetStateAnimationProgress(Progress);
	}
}

bool UEvacLocomotionLayers::ShouldTurnInPlace() const
{
	return IsValid(Body) && Body->ShouldTurnInPlace();
}

bool UEvacLocomotionLayers::IsTurnCurveFinished() const
{
	return !IsValid(Body) || Body->GetLocomotion().IsTurnCurveFinished();
}

const FEvacCardinalAnimations& UEvacLocomotionLayers::GetSetForGait(const FEvacCardinalAnimations& Walk, const FEvacCardinalAnimations& Run,
	const FEvacCardinalAnimations& Crouch) const
{
	if (IsValid(Body) && Body->GetLocomotion().GetGait() == EEvacGait::Crouch)
	{
		return IsValid(Crouch.Forward) ? Crouch : Walk;
	}
	const bool bWalks = IsValid(Body) && Body->GetLocomotion().GetGait() == EEvacGait::Walk;
	return bWalks ? Walk : Run;
}

void UEvacLocomotionLayers::UpdateIdle(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	// Blend time between the standing and the crouched idle, s.
	constexpr float IdleBlendTime = 0.2f;
	if (!IsValid(Body))
	{
		return;
	}
	FEvacLocomotionSolver& Locomotion = Body->GetLocomotion();
	Locomotion.RequestRootYawOffsetMode(EEvacRootYawOffsetMode::Accumulate);

	FSequencePlayerReference Player;
	const bool bCrouchedIdle = Locomotion.IsCrouched() && IsValid(CrouchIdle);
	UAnimSequence* Standing = bCrouchedIdle ? CrouchIdle : Idle;
	if (EvacLocomotionLayers::GetPlayer(Node, Player) && IsValid(Standing))
	{
		const float BlendTime = Body->WasWeaponJustDrawn() ? 0.f : IdleBlendTime;
		USequencePlayerLibrary::SetSequenceWithInertialBlending(Context, Player, Standing, BlendTime);
	}
}

void UEvacLocomotionLayers::SetupTurnInPlace(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequenceEvaluatorReference Evaluator;
	if (!IsValid(Body) || !EvacLocomotionLayers::GetEvaluator(Node, Evaluator))
	{
		return;
	}
	FEvacLocomotionSolver& Locomotion = Body->GetLocomotion();

	// With a negative offset the feet point to the left of the body, so they turn to the right.
	const float Offset = Locomotion.GetRootYawOffset();
	const bool bTurnRight = Offset < 0.f;
	const bool bLargeTurn = FMath::Abs(Offset) >= TurnInPlace180Angle;
	const bool bCrouchedTurn = Locomotion.IsCrouched() && IsValid(CrouchTurnInPlace.Left90);
	const FEvacTurnInPlaceAnimations& Turns = bCrouchedTurn ? CrouchTurnInPlace : TurnInPlace;
	if (bTurnRight)
	{
		CurrentTurnAnimation = bLargeTurn ? Turns.Right180 : Turns.Right90;
	}
	else
	{
		CurrentTurnAnimation = bLargeTurn ? Turns.Left180 : Turns.Left90;
	}

	CurrentTurnTime = 0.f;
	USequenceEvaluatorLibrary::SetSequence(Evaluator, CurrentTurnAnimation);
	USequenceEvaluatorLibrary::SetExplicitTime(Evaluator, 0.f);
	Locomotion.BeginTurnInPlace();
}

void UEvacLocomotionLayers::UpdateTurnInPlace(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequenceEvaluatorReference Evaluator;
	if (!IsValid(Body) || !EvacLocomotionLayers::GetEvaluator(Node, Evaluator))
	{
		return;
	}
	FEvacLocomotionSolver& Locomotion = Body->GetLocomotion();

	// The play rate increases between these two lag angles, degrees.
	constexpr float SlowestAtLag = 90.f;
	constexpr float FastestAtLag = 180.f;
	const float Lag = FMath::Abs(Locomotion.GetRootYawOffset());
	const float PlayRate = FMath::GetMappedRangeValueClamped(FVector2f(SlowestAtLag, FastestAtLag),
		FVector2f(1.f, TurnInPlaceMaxPlayRate), Lag);
	USequenceEvaluatorLibrary::AdvanceTime(Context, Evaluator, PlayRate);
	CurrentTurnTime = USequenceEvaluatorLibrary::GetAccumulatedTime(Evaluator);

	Body->ApplyTurnYawCurve();
	Locomotion.RequestRootYawOffsetMode(EEvacRootYawOffsetMode::Accumulate);
}

void UEvacLocomotionLayers::SetupTurnRecovery(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequencePlayerReference Player;
	if (!EvacLocomotionLayers::GetPlayer(Node, Player) || !IsValid(CurrentTurnAnimation))
	{
		return;
	}
	USequencePlayerLibrary::SetSequence(Player, CurrentTurnAnimation);
	USequencePlayerLibrary::SetAccumulatedTime(Player, CurrentTurnTime);
	bTurnRecoveryFinished = false;
}

void UEvacLocomotionLayers::UpdateTurnRecovery(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	// The recovery counts as finished beyond this share of its length.
	constexpr float FinishedProgress = 0.95f;
	if (IsValid(Body))
	{
		Body->GetLocomotion().RequestRootYawOffsetMode(EEvacRootYawOffsetMode::Accumulate);
	}
	bTurnRecoveryFinished = EvacLocomotionLayers::GetNormalizedTime(Node) >= FinishedProgress;
}

void UEvacLocomotionLayers::SetupStart(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequenceEvaluatorReference Evaluator;
	if (!IsValid(Body) || !EvacLocomotionLayers::GetEvaluator(Node, Evaluator))
	{
		return;
	}
	FEvacLocomotionSolver& Locomotion = Body->GetLocomotion();

	StartDirection = Locomotion.GetVelocityDirection();
	USequenceEvaluatorLibrary::SetSequence(Evaluator, GetSetForGait(WalkStart, RunStart, CrouchStart).Get(StartDirection));
	USequenceEvaluatorLibrary::SetExplicitTime(Evaluator, 0.f);
	Locomotion.SetStartAnimationProgress(0.f, StartDirection);
}

void UEvacLocomotionLayers::UpdateStart(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequenceEvaluatorReference Evaluator;
	if (!IsValid(Body) || !EvacLocomotionLayers::GetEvaluator(Node, Evaluator))
	{
		return;
	}
	FEvacLocomotionSolver& Locomotion = Body->GetLocomotion();

	// The start animation covers the same distance as the capsule, regardless of the frame rate and the speed.
	UAnimDistanceMatchingLibrary::AdvanceTimeByDistanceMatching(Context, Evaluator, Locomotion.GetDisplacementSinceLastUpdate(),
		DistanceCurveName, StartPlayRateClamp);

	const UAnimSequenceBase* Sequence = USequenceEvaluatorLibrary::GetSequence(Evaluator);
	const float Length = IsValid(Sequence) ? Sequence->GetPlayLength() : 0.f;
	const float Progress = Length > 0.f ? USequenceEvaluatorLibrary::GetAccumulatedTime(Evaluator) / Length : 1.f;
	Locomotion.SetStartAnimationProgress(Progress, StartDirection);
}

void UEvacLocomotionLayers::UpdateCycle(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequencePlayerReference Player;
	if (!IsValid(Body) || !EvacLocomotionLayers::GetPlayer(Node, Player))
	{
		return;
	}
	const FEvacLocomotionSolver& Locomotion = Body->GetLocomotion();

	UAnimSequence* Cycle = nullptr;
	if (Locomotion.GetGait() == EEvacGait::Sprint && IsValid(SprintCycle))
	{
		Cycle = SprintCycle;
	}
	else
	{
		Cycle = GetSetForGait(WalkCycle, RunCycle, CrouchCycle).Get(Locomotion.GetVelocityDirection());
	}

	const float BlendTime = Body->WasWeaponJustDrawn() ? 0.f : CycleBlendTime;
	USequencePlayerLibrary::SetSequenceWithInertialBlending(Context, Player, Cycle, BlendTime);
	// A cycle that runs in place has no root motion to read its speed from, so the measured speed is used instead. The crouch
	// cycles have root motion in every set.
	const bool bCrouchCycle = Locomotion.GetGait() == EEvacGait::Crouch && IsValid(CrouchCycle.Forward);
	FVector4 Speeds(0.f, 0.f, 0.f, 0.f);
	if (!bCrouchCycle)
	{
		Speeds = Locomotion.GetGait() == EEvacGait::Run ? RunCycleSpeeds : WalkCycleSpeeds;
	}
	const float InPlaceSpeed = Cycle == SprintCycle ? SprintCycleSpeed : Speeds[static_cast<int32>(Locomotion.GetVelocityDirection())];
	if (InPlaceSpeed > 0.f)
	{
		const float PlayRate = Locomotion.GetDisplacementSpeed() / InPlaceSpeed;
		USequencePlayerLibrary::SetPlayRate(Player, FMath::Clamp(PlayRate, SprintPlayRateClamp.X, SprintPlayRateClamp.Y));
		return;
	}
	// Stride warping makes up the remaining difference between the speed of the animation and the actual speed.
	UAnimDistanceMatchingLibrary::SetPlayrateToMatchSpeed(Player, Locomotion.GetDisplacementSpeed(), CyclePlayRateClamp);
}

void UEvacLocomotionLayers::SetupStop(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequenceEvaluatorReference Evaluator;
	if (!IsValid(Body) || !EvacLocomotionLayers::GetEvaluator(Node, Evaluator))
	{
		return;
	}
	FEvacLocomotionSolver& Locomotion = Body->GetLocomotion();

	USequenceEvaluatorLibrary::SetSequence(Evaluator, GetSetForGait(WalkStop, RunStop, CrouchStop).Get(Locomotion.GetVelocityDirection()));
	bStopCutShort = Body->WereLayersJustRelinked();
	if (bStopCutShort)
	{
		// The stop started in another set. Playing it again would brake a second time and make the body dip. Its last frame leads
		// into the idle through the transition blend.
		EvacLocomotionLayers::HoldLastFrame(Evaluator);
	}
	else
	{
		// Start at the frame that matches the remaining distance. If the capsule is already standing, that is the end of the
		// braking.
		const float DistanceToGo = Locomotion.HasVelocity() ? Locomotion.GetDistanceToStop() : 0.f;
		UAnimDistanceMatchingLibrary::DistanceMatchToTarget(Evaluator, FMath::Max(DistanceToGo, 0.f), DistanceCurveName);
	}
	Locomotion.SetStateAnimationProgress(EvacLocomotionLayers::GetNormalizedTime(Node));
}

void UEvacLocomotionLayers::UpdateStop(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequenceEvaluatorReference Evaluator;
	if (!IsValid(Body) || !EvacLocomotionLayers::GetEvaluator(Node, Evaluator))
	{
		return;
	}
	FEvacLocomotionSolver& Locomotion = Body->GetLocomotion();

	if (bStopCutShort)
	{
		// Set in every update, because the evaluator may return to the start after the layer was linked.
		EvacLocomotionLayers::HoldLastFrame(Evaluator);
	}
	else if (Locomotion.HasVelocity() && Locomotion.GetDistanceToStop() > 0.f)
	{
		// The character is still sliding: show the frame where the feet are as far from rest as the capsule.
		UAnimDistanceMatchingLibrary::DistanceMatchToTarget(Evaluator, Locomotion.GetDistanceToStop(), DistanceCurveName);
	}
	else
	{
		// The character is standing: let the rest of the animation play out at normal speed.
		USequenceEvaluatorLibrary::AdvanceTime(Context, Evaluator, 1.f);
	}
	Locomotion.SetStateAnimationProgress(EvacLocomotionLayers::GetNormalizedTime(Node));
}

void UEvacLocomotionLayers::SetupPivot(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequenceEvaluatorReference Evaluator;
	if (!IsValid(Body) || !EvacLocomotionLayers::GetEvaluator(Node, Evaluator))
	{
		return;
	}
	FEvacLocomotionSolver& Locomotion = Body->GetLocomotion();

	USequenceEvaluatorLibrary::SetSequence(Evaluator, GetSetForGait(WalkPivot, RunPivot, CrouchPivot).Get(Locomotion.GetPivotDirection()));
	USequenceEvaluatorLibrary::SetExplicitTime(Evaluator, 0.f);
	Locomotion.SetStateAnimationProgress(0.f);
}

void UEvacLocomotionLayers::UpdatePivot(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequenceEvaluatorReference Evaluator;
	if (!IsValid(Body) || !EvacLocomotionLayers::GetEvaluator(Node, Evaluator))
	{
		return;
	}
	FEvacLocomotionSolver& Locomotion = Body->GetLocomotion();

	if (Locomotion.IsMovingTowardPivot())
	{
		// Before the turning point, the remaining distance to it sets the time.
		UAnimDistanceMatchingLibrary::DistanceMatchToTarget(Evaluator, Locomotion.GetDistanceToPivot(), DistanceCurveName);
	}
	else
	{
		// After it, the distance traveled in the new direction does.
		UAnimDistanceMatchingLibrary::AdvanceTimeByDistanceMatching(Context, Evaluator, Locomotion.GetDisplacementSinceLastUpdate(),
			DistanceCurveName, PivotPlayRateClamp);
	}
	Locomotion.SetStateAnimationProgress(EvacLocomotionLayers::GetNormalizedTime(Node));
}

void UEvacLocomotionLayers::SetupFallLand(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequenceEvaluatorReference Evaluator;
	if (!EvacLocomotionLayers::GetEvaluator(Node, Evaluator))
	{
		return;
	}
	USequenceEvaluatorLibrary::SetSequence(Evaluator, FallLand);
	USequenceEvaluatorLibrary::SetExplicitTime(Evaluator, 0.f);
	if (IsValid(Body))
	{
		Body->GetLocomotion().SetStateAnimationProgress(0.f);
	}
}

void UEvacLocomotionLayers::UpdateFallLand(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	FSequenceEvaluatorReference Evaluator;
	if (!IsValid(Body) || !EvacLocomotionLayers::GetEvaluator(Node, Evaluator))
	{
		return;
	}
	FEvacLocomotionSolver& Locomotion = Body->GetLocomotion();

	if (Locomotion.IsOnGround())
	{
		USequenceEvaluatorLibrary::AdvanceTime(Context, Evaluator, 1.f);
	}
	else
	{
		// The feet reach the ground in the animation exactly when the capsule does.
		UAnimDistanceMatchingLibrary::DistanceMatchToTarget(Evaluator, Locomotion.GetGroundDistance(), GroundDistanceCurveName);
	}
	Locomotion.SetStateAnimationProgress(EvacLocomotionLayers::GetNormalizedTime(Node));
}
