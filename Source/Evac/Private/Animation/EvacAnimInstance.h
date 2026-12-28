#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimExecutionContext.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimNodeReference.h"
#include "Animation/EvacAnimTypes.h"
#include "Animation/EvacBodyAnimGatherer.h"
#include "Animation/EvacBodyAnimTuning.h"
#include "Animation/EvacLocomotionSolver.h"
#include "Animation/EvacMotionMatchingSolver.h"
#include "Animation/EvacOverlaySolver.h"
#include "Animation/EvacUpperBodySolver.h"
#include "Animation/PoseSnapshot.h"
#include "Animation/TrajectoryTypes.h"
#include "EvacAnimInstance.generated.h"

class UAnimSequence;
class UBlendSpace;

/**
 * The animation instance of the hidden body (the Manny skeleton) that drives every character. The game thread copies the character's data,
 * see FEvacBodyAnimGatherer, and the worker thread turns the copy into the values the graph reads. The poses come from the linked
 * locomotion layers, see UEvacLocomotionLayers, or from motion matching.
 */
UCLASS()
class UEvacAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(const float DeltaSeconds) override;
	virtual void NativeThreadSafeUpdateAnimation(const float DeltaSeconds) override;

	float GetLeftHandGripWeight() const
	{
		return LeftHandGripAlpha;
	}
	float GetPushHandsWeight() const
	{
		return PushHandsAlpha;
	}

	/** The locomotion layers read it and report the progress of their states to it. */
	FEvacLocomotionSolver& GetLocomotion()
	{
		return Locomotion;
	}

	/** Call in every update of a turn-in-place animation. Turns the feet along with it. */
	void ApplyTurnYawCurve();

	// Transition rules of the state machine, one function per rule, so that every rule graph is a single node.

	/** Idle to Start, Stop to Start. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool ShouldStart() const;

	/** Start, Cycle or Pivot to Stop. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool ShouldStop() const;

	/** Cycle to Pivot. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool ShouldPivot() const;

	/** Start to Cycle: the start animation has progressed far enough, or the direction has changed. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool ShouldEnterCycle() const;

	/** Idle to TurnInPlace. */
	bool ShouldTurnInPlace() const;

	/** Any ground state to JumpStart. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool ShouldJump() const;

	/** Any ground state to FallLoop: the character has left the ground without jumping. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool ShouldFall() const;

	/** JumpStartLoop to JumpApex. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool IsNearJumpApex() const;

	/** FallLoop to FallLand: the ground is close, or the character is already on it. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool ShouldLand() const;

	/** Stop to Idle, JumpStart to JumpStartLoop, JumpApex to FallLoop. The layers report the state's progress. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool IsStateAnimationFinished() const;

	/** Pivot to Cycle. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool ShouldLeavePivot() const;

	/** FallLand to Cycle. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool ShouldMoveAfterLanding() const;

	/** FallLand to Idle, once the landing animation is over. */
	UFUNCTION(BlueprintPure, Category = "Evac|Transitions", meta = (BlueprintThreadSafe))
	bool ShouldFinishLanding() const;

	/** Game thread only. bInUnarmed means that the new set is the one without a weapon. */
	void NoteLayersRelinked(const bool bInUnarmed)
	{
		LayersRelinkedFrame = GFrameCounter;
		bRelinkedUnarmed = bInUnarmed;
	}

	/**
	 * A state entered right after a relink continues the same movement with another animation set, so its animation must not
	 * start over.
	 */
	bool WereLayersJustRelinked() const
	{
		return LayersRelinkedFrame != 0 && GFrameCounter - LayersRelinkedFrame <= 1;
	}

	/**
	 * The pose must change at once then: there is no animation for drawing a weapon, and a blend would look like a slow one. A weapon
	 * that is put away does need the blend, or the hands would jump down.
	 */
	bool WasWeaponJustDrawn() const
	{
		return WereLayersJustRelinked() && !bRelinkedUnarmed;
	}

	/** Null for none. */
	void SetAimOffset(UBlendSpace* InAimOffset)
	{
		AimOffsetBlendSpace = InAimOffset;
	}

	/** Null for a set without aiming. */
	void SetAimingPoses(UAnimSequence* InIdle, UBlendSpace* InAimOffset)
	{
		AimingIdle = InIdle;
		AimingAimOffsetBlendSpace = InAimOffset;
	}

	/** InIdle is the set's standing idle, which shows how its weapon is held. */
	void SetHoldPose(UAnimSequence* InIdle, const bool bInFirearm)
	{
		HoldIdle = InIdle;
		bHoldIsFirearm = bInFirearm;
	}

	/** A set without clips is moved by the state machine. */
	void SetMotionSet(const FEvacMotionSet& InSet)
	{
		MotionMatching.SetClips(InSet);
	}

	/** Bound to On Update of the motion matching node. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Motion Matching", meta = (BlueprintThreadSafe))
	void UpdateMotionMatching(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** Bound to On Update of the sequence player of the hold pose. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Aim", meta = (BlueprintThreadSafe))
	void UpdateHoldIdle(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** Bound to On Update of the sequence player of the aiming pose. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Aim", meta = (BlueprintThreadSafe))
	void UpdateAimingIdle(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** Bound to On Update of the aim offset used while aiming. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Aim", meta = (BlueprintThreadSafe))
	void UpdateAimingAimOffset(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	/** Bound to On Update of the hip aim offset. The blend space set in the graph does not turn the upper body. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Aim", meta = (BlueprintThreadSafe))
	void UpdateHipAimOffset(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

private:
	/** Game thread only, because it reads the movement component. */
	void UpdateTrajectory(const float DeltaSeconds);

	/** Copies the results of the solvers into the fields that the graph reads. */
	void PublishToGraph();

	/** On the ground plane. Drives stride warping. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Location", meta = (AllowPrivateAccess = "true"))
	float DisplacementSpeed = 0.f;

	/** Relative to the lower body, which is turned by the root yaw offset. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Velocity", meta = (AllowPrivateAccess = "true"))
	float LocalVelocityDirectionAngleWithOffset = 0.f;

	/**
	 * Angle between the actual movement and the direction of the animation being played. The orientation warping node turns the
	 * legs by it, so four animations cover every direction.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Velocity", meta = (AllowPrivateAccess = "true"))
	float OrientationWarpingAngle = 0.f;

	/** Motion matching is driving the legs, not the state machine. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Motion Matching", meta = (AllowPrivateAccess = "true"))
	bool bMotionMatching = false;

	/**
	 * Multiplies the play rate chosen by the search, to make up half of the difference between the speed of the clips and that of
	 * the character.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Motion Matching", meta = (AllowPrivateAccess = "true"))
	float MotionPlayRate = 1.f;

	/** Where the character has been and is going, scaled to the speed of the clips so that the search can compare it with theirs. */
	UPROPERTY(BlueprintReadOnly, Transient, Category = "Evac|Motion Matching", meta = (AllowPrivateAccess = "true"))
	FTransformTrajectory MotionTrajectory;

	/**
	 * Which seated pose replaces the full-body pose: 0 for none, 1 for the driver, 2 for the passenger. The index of the Blend
	 * Poses by int node at the end of the body graph.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Vehicle", meta = (AllowPrivateAccess = "true"))
	int32 SeatPose = 0;

	/** Position of the steering wheel, from -1 (full left) to 1 (full right). The axis of the steering blend space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Vehicle", meta = (AllowPrivateAccess = "true"))
	float Steering = 0.f;

	/** Weight of the Two Bone IK that holds the driver's wrists on the rim of the steering wheel, 0 to 1. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Vehicle", meta = (AllowPrivateAccess = "true"))
	float SteerIKAlpha = 0.f;

	/** Position of the right wrist on the rim, in body component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Vehicle", meta = (AllowPrivateAccess = "true"))
	FVector SteerRightHand = FVector::ZeroVector;

	/** Position of the left wrist on the rim, in body component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Vehicle", meta = (AllowPrivateAccess = "true"))
	FVector SteerLeftHand = FVector::ZeroVector;

	/**
	 * How much the right arm takes the pose of carrying the gas can, 0 to 1: the first frame of the pouring animation layered
	 * over the locomotion from the right clavicle down.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Carrying", meta = (AllowPrivateAccess = "true"))
	float CarryArmAlpha = 0.f;

	/**
	 * Weight of the Two Bone IK that holds the right hand at RightHandIKLocation, 0 to 1. The same fields are used for everything held with
	 * both hands: a pouring gas can, a pushed object, and a gun raised at a wall.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Carrying", meta = (AllowPrivateAccess = "true"))
	float RightHandIKAlpha = 0.f;

	/** Body component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Carrying", meta = (AllowPrivateAccess = "true"))
	FVector RightHandIKLocation = FVector::ZeroVector;

	/** Body component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Carrying", meta = (AllowPrivateAccess = "true"))
	FRotator RightHandIKRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Evac|Carrying", meta = (AllowPrivateAccess = "true"))
	float LeftHandIKAlpha = 0.f;

	/** Body component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Carrying", meta = (AllowPrivateAccess = "true"))
	FVector LeftHandIKLocation = FVector::ZeroVector;

	/** How much the left hand is also rotated to PushLeftHandRotation, 0 to 1. Above 0 only while a heavy object is being pushed. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Carrying", meta = (AllowPrivateAccess = "true"))
	float PushHandsAlpha = 0.f;

	/** Rotation of the left hand with its palm on the pushed object, in body component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Carrying", meta = (AllowPrivateAccess = "true"))
	FRotator PushLeftHandRotation = FRotator::ZeroRotator;

	/** Lean toward the object in the hands, added to spine_01 in component space before the hand IK. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Carrying", meta = (AllowPrivateAccess = "true"))
	FRotator HandsSpineRotation = FRotator::ZeroRotator;

	/**
	 * Weight of the Two Bone IK at the end of the body graph that holds the left hand on the weapon, 0 to 1. 0 while a montage
	 * other than the shot needs the hands, and for a character that is down or seated.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Weapon Grip", meta = (AllowPrivateAccess = "true"))
	float LeftHandGripAlpha = 0.f;

	/** Position of the left hand relative to the right hand's bone, from the weapon's data. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Weapon Grip", meta = (AllowPrivateAccess = "true"))
	FVector LeftHandGripLocation = FVector::ZeroVector;

	/** In the same space as LeftHandGripLocation. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Weapon Grip", meta = (AllowPrivateAccess = "true"))
	FRotator LeftHandGripRotation = FRotator::ZeroRotator;

	/** Pitch of the camera relative to the capsule. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Aim", meta = (AllowPrivateAccess = "true"))
	float AimPitch = 0.f;

	/** Yaw of the camera relative to the lower body: nonzero only while the feet lag behind. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Aim", meta = (AllowPrivateAccess = "true"))
	float AimYaw = 0.f;

	/**
	 * Yaw of the camera relative to the capsule, for the aim offset used when aiming down sights. The aiming pose is layered over
	 * the upper body in mesh space, so it does not include the lag of the feet.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Aim", meta = (AllowPrivateAccess = "true"))
	float AimingAimYaw = 0.f;

	/**
	 * Spine rotation for leaning out, including the correction for a clip that bends too far forward. Added in component space
	 * before the aim rotation.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Aim", meta = (AllowPrivateAccess = "true"))
	FRotator LeanSpineRotation = FRotator::ZeroRotator;

	/** Sideways shift of the hips when leaning, in component space. Foot placement keeps the feet where they are. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Aim", meta = (AllowPrivateAccess = "true"))
	FVector LeanPelvisOffset = FVector::ZeroVector;

	/**
	 * One third of the rotation that brings the barrel to the point under the crosshair, applied to each of three spine bones in
	 * component space. The aim offset alone misses close targets, because the camera is beside the shooter.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Aim", meta = (AllowPrivateAccess = "true"))
	FRotator AimSpineRotation = FRotator::ZeroRotator;

	/** Aim offset of the linked set, applied over the whole pose. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Aim", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBlendSpace> AimOffsetBlendSpace;

	/** How much the aiming pose and its aim offset cover the upper body, 0 to 1. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Aim", meta = (AllowPrivateAccess = "true"))
	float AimingAlpha = 0.f;

	/** Aiming pose of the linked set, null for a set without aiming. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Aim", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequence> AimingIdle;

	UPROPERTY(Transient)
	TObjectPtr<UBlendSpace> AimingAimOffsetBlendSpace;

	/**
	 * How much the pose of holding a firearm covers the upper body, 0 to 1. Used when crouched, because the crouch clips do not
	 * hold the weapon.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Aim", meta = (AllowPrivateAccess = "true"))
	float HoldAlpha = 0.f;

	/** The pose for HoldAlpha and GripAlpha: the standing idle of the linked set. */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> HoldIdle;

	/** How much the fingers close on a tool, 0 to 1: the hold pose from hand_r down, because the hands are empty in the clips. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Aim", meta = (AllowPrivateAccess = "true"))
	float GripAlpha = 0.f;

	/** Weight of foot placement: 1 when standing, 0 when lying down, where it would lift the body off the floor. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Feet", meta = (AllowPrivateAccess = "true"))
	float FootPlacementAlpha = 1.f;

	/** The pose in which a ragdoll came to rest. A survivor's comes from the server, an enemy's is computed by each machine. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Ragdoll", meta = (AllowPrivateAccess = "true"))
	FPoseSnapshot RestPose;

	/** How much the rest pose covers everything else, 0 to 1: full while the body is lying, fading out during the get-up. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Ragdoll", meta = (AllowPrivateAccess = "true"))
	float RestPoseAlpha = 0.f;

	/** Yaw of the lower body relative to the capsule. Applied by the Rotate Root Bone node. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Turn In Place", meta = (AllowPrivateAccess = "true"))
	float RootYawOffset = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac")
	FEvacBodyAnimTuning Tuning;

	/** The trajectory before scaling. The generator continues it from frame to frame. */
	FTransformTrajectory PlainTrajectory;

	float TrajectoryYaw = 0.f;

	/** HoldIdle holds a firearm, not a tool. */
	bool bHoldIsFirearm = false;

	UPROPERTY(Transient)
	FEvacBodyAnimGatherer Gatherer;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Evac")
	FEvacLocomotionSolver Locomotion;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Evac")
	FEvacMotionMatchingSolver MotionMatching;

	FEvacUpperBodySolver UpperBody;
	FEvacOverlaySolver Overlay;

	/** Frame in which the layers were last linked, 0 if never. */
	uint64 LayersRelinkedFrame = 0;
	bool bRelinkedUnarmed = false;
};
