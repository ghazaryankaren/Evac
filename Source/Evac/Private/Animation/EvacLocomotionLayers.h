#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimExecutionContext.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimNodeReference.h"
#include "Animation/EvacAnimTypes.h"
#include "EvacLocomotionLayers.generated.h"

class UAnimSequence;
class UBlendSpace;
class UEvacAnimInstance;

/**
 * Base class of the animation blueprints that hold one locomotion set each: unarmed, or for one kind of weapon. The body's state
 * machine calls a layer in each state, so a child blueprint makes a new set just by replacing the animations below.
 *
 * These functions are bound to the nodes of the layer graphs and run on the worker thread.
 */
UCLASS(Abstract)
class UEvacLocomotionLayers : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;

	/** Keeps the feet planted while the camera turns. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void UpdateIdle(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** For a sequence evaluator: picks the side and 90 or 180 degrees. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void SetupTurnInPlace(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** Advances the turn, faster when the feet lag farther behind. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void UpdateTurnInPlace(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** For a sequence player: the rest of the same turn animation, which movement can interrupt. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void SetupTurnRecovery(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** Keeps the feet planted and detects the end of the animation. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void UpdateTurnRecovery(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** For a sequence evaluator. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void SetupStart(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** Advances the animation by the distance traveled and reports its progress. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void UpdateStart(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** For a sequence player: matches its play rate to the speed. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void UpdateCycle(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** For a sequence evaluator: starts at the frame that matches the predicted distance to the stop. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void SetupStop(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** Follows the predicted distance, then lets the animation settle once the character stands still. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void UpdateStop(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** For a sequence evaluator. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void SetupPivot(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** Follows the distance to the turning point, then the distance traveled after it. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void UpdatePivot(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** For a sequence evaluator. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void SetupFallLand(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** Follows the distance to the ground, so that the feet touch it when the capsule does. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void UpdateFallLand(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/**
	 * Bound to On Become Relevant of the sequence node in a state with a single simple animation, such as the start and apex of a
	 * jump.
	 */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void ResetStateProgress(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** Bound to On Update of the same node. Works for sequence players and evaluators. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Locomotion", meta = (BlueprintThreadSafe))
	void TrackStateProgress(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	// Transition rules of the turn-in-place state machine inside the idle layer.

	/** Idle to TurnInPlace, TurnRecovery to TurnInPlace. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool ShouldTurnInPlace() const;

	/** TurnInPlace to TurnRecovery. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool IsTurnCurveFinished() const;

	/** TurnRecovery to Idle. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool IsTurnRecoveryFinished() const
	{
		return bTurnRecoveryFinished;
	}

private:
	/** Falls back to Walk if there are no crouch animations. */
	const FEvacCardinalAnimations& GetSetForGait(const FEvacCardinalAnimations& Walk, const FEvacCardinalAnimations& Run,
		const FEvacCardinalAnimations& Crouch) const;

	// The animation set, overridden by a child blueprint.

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Idle", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Idle", meta = (AllowPrivateAccess = "true"))
	FEvacTurnInPlaceAnimations TurnInPlace;

	/** Motion matching clips of this set. If empty, the animations below are used instead. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Motion Matching", meta = (AllowPrivateAccess = "true"))
	FEvacMotionSet Motion;

	/** Crouch animations. If empty, the standing idle and the walk are used instead. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Crouch", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequence> CrouchIdle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Crouch", meta = (AllowPrivateAccess = "true"))
	FEvacTurnInPlaceAnimations CrouchTurnInPlace;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Crouch", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations CrouchStart;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Crouch", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations CrouchCycle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Crouch", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations CrouchStop;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Crouch", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations CrouchPivot;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Walk", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations WalkStart;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Walk", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations WalkCycle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Walk", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations WalkStop;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Walk", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations WalkPivot;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Run", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations RunStart;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Run", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations RunCycle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Run", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations RunStop;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Run", meta = (AllowPrivateAccess = "true"))
	FEvacCardinalAnimations RunPivot;

	/** Forward only: the movement component allows sprinting only close to the facing direction. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Sprint", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequence> SprintCycle;

	/**
	 * Ground speed the sprint cycle was authored for. Needed for a cycle that runs in place, because it has no root motion for
	 * the engine to read the speed from. 0 means the play rate follows the root motion.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Sprint", meta = (AllowPrivateAccess = "true", ClampMin = "0", Units = "cm/s"))
	float SprintCycleSpeed = 0.f;

	/**
	 * Same as SprintCycleSpeed, but for the walk cycles, one per direction: X forward, Y right, Z backward, W left. 0 means the
	 * play rate follows the root motion.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Animations|Walk", meta = (AllowPrivateAccess = "true"))
	FVector4 WalkCycleSpeeds = FVector4(0.f, 0.f, 0.f, 0.f);

	/** Same as WalkCycleSpeeds, but for the run cycles. */
	UPROPERTY(EditDefaultsOnly, Category = "Animations|Run", meta = (AllowPrivateAccess = "true"))
	FVector4 RunCycleSpeeds = FVector4(0.f, 0.f, 0.f, 0.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Jump", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequence> JumpStart;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Jump", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequence> JumpStartLoop;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Jump", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequence> JumpApex;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Jump", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequence> FallLoop;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Jump", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequence> FallLand;

	/** Softens the landing when the character is already moving again. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Jump", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequence> LandRecoveryAdditive;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Aim", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBlendSpace> AimOffset;

	/** For the upper body. If empty, this set has no aiming. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Aim", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequence> AimingIdle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animations|Aim", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBlendSpace> AimingAimOffset;

	/**
	 * Minimum and maximum play rate of a cycle that runs in place. The range is wide, because without root motion stride warping
	 * cannot make up the rest.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Tuning")
	FVector2D SprintPlayRateClamp = FVector2D(0.5f, 2.f);

	/** Minimum and maximum play rate that distance matching can give the start animation. */
	UPROPERTY(EditDefaultsOnly, Category = "Tuning")
	FVector2D StartPlayRateClamp = FVector2D(0.6f, 5.f);

	/** Minimum and maximum play rate of a cycle with root motion. */
	UPROPERTY(EditDefaultsOnly, Category = "Tuning")
	FVector2D CyclePlayRateClamp = FVector2D(0.8f, 1.2f);

	UPROPERTY(EditDefaultsOnly, Category = "Tuning")
	FVector2D PivotPlayRateClamp = FVector2D(0.6f, 5.f);

	/** Blend time when the cycle changes direction or gait. */
	UPROPERTY(EditDefaultsOnly, Category = "Tuning", meta = (ClampMin = "0", Units = "s"))
	float CycleBlendTime = 0.2f;

	/** When the feet lag at least this far, they turn with the 180 degree animation. */
	UPROPERTY(EditDefaultsOnly, Category = "Tuning", meta = (ClampMin = "0", ClampMax = "180", Units = "deg"))
	float TurnInPlace180Angle = 130.f;

	/** Play rate of a turn when the feet lag 180 degrees behind. */
	UPROPERTY(EditDefaultsOnly, Category = "Tuning", meta = (ClampMin = "1"))
	float TurnInPlaceMaxPlayRate = 1.7f;

	/** Curve with the distance traveled in the start, stop and pivot animations. */
	UPROPERTY(EditDefaultsOnly, Category = "Tuning")
	FName DistanceCurveName = TEXT("Distance");

	/** Curve with the distance to the ground in the landing animation. */
	UPROPERTY(EditDefaultsOnly, Category = "Tuning")
	FName GroundDistanceCurveName = TEXT("GroundDistance");

	/** The body's animation instance that this layer is linked to. It has all the movement data. */
	UPROPERTY(Transient)
	TObjectPtr<UEvacAnimInstance> Body;

	/** The layer was linked in the middle of a stop: show the last frame of the stop instead of playing it again. */
	bool bStopCutShort = false;

	EEvacCardinalDirection StartDirection = EEvacCardinalDirection::Forward;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> CurrentTurnAnimation;

	/** Current time in the turn animation. The recovery continues from there. */
	float CurrentTurnTime = 0.f;
	bool bTurnRecoveryFinished = false;
};
