#pragma once

#include "Animation/EvacAnimInputs.h"
#include "CoreMinimal.h"
#include "EvacBodyAnimGatherer.generated.h"

class ACharacter;
class AEvacCharacter;
class AEvacGasCan;
class AEvacPushable;
class UAnimInstance;
class UAnimMontage;
class UEvacMovementComponent;
class UMeshComponent;
struct FPoseSnapshot;

/**
 * Reads the game state for the animation of a body and keeps the copy that the worker thread uses. Everything except GetInputs is game
 * thread only.
 */
USTRUCT()
struct FEvacBodyAnimGatherer
{
	GENERATED_BODY()

public:
	/** Finds the character that owns the instance and starts with an empty copy. */
	void SetInstance(UAnimInstance* InInstance);

	/**
	 * Without a character, marks the copy as invalid.
	 *
	 * @param InDeltaSeconds Time step of the animation, s. Not the frame time: the server updates a remote player's pose with that
	 * player's moves.
	 * @param OutRestPose Receives the ragdoll's rest pose once per fall.
	 */
	void Gather(const float InDeltaSeconds, FPoseSnapshot& OutRestPose);

	const FEvacAnimInputs& GetInputs() const
	{
		return Inputs;
	}

	/** How a hand is shared between a raised gun and a pushed object: both use the same IK. */
	struct FHandShare
	{
		/** Weight of the IK, 0 to 1. */
		float Alpha = 0.f;

		/** Where the hand is on its way from the gun, at 0, to the object, at 1. */
		float ToObject = 0.f;
	};

	/** The parameters are how far the gun is raised and how far the hands have moved onto the object, 0 to 1. */
	static FHandShare ShareHand(const float GunUpAlpha, const float PushAlpha);

private:
	// The parts of Gather, in the order they must run: later ones read what earlier ones wrote. Own and InOwn are the character cast to the
	// game's own class, or null. A null one has no seat, stance, rest pose, gas can or weapon.

	void GatherMovement();
	void GatherSeat(const AEvacCharacter* Own);
	void GatherStance(const AEvacCharacter* Own, const AEvacGasCan* GasCan, const AEvacPushable* Pushed);

	/** Copies the ragdoll's rest pose once per fall. */
	void GatherRestPose(const AEvacCharacter* InOwn, FPoseSnapshot& OutRestPose);

	/** Playing is the ability system's current montage, null if there is none: an animated pour needs no IK. */
	void GatherPour(const AEvacCharacter* Own, const AEvacGasCan* GasCan, const UAnimMontage* Playing);

	/** Hands on a pushed object use the pouring IK while nothing is being poured. */
	void GatherPushHands(const AEvacPushable* Pushed, const UAnimMontage* Playing, const float DeltaSeconds);

	void GatherWeapon(const AEvacCharacter* Own, const float DeltaSeconds);

	/**
	 * Raises the gun in front of the shoulder, or lowers it. The hands ease down even if the gun is already gone from them.
	 *
	 * @param Gun Null if there is none in the hands.
	 * @param bTwoHanded Whether the left hand holds the gun too.
	 */
	void UpdateGunUp(const UMeshComponent* Gun, const bool bTwoHanded, const bool bUp, const float DeltaSeconds);

	UPROPERTY(Transient)
	TObjectPtr<UAnimInstance> Instance;

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> Character;

	UPROPERTY(Transient)
	TObjectPtr<UEvacMovementComponent> Movement;

	FEvacAnimInputs Inputs;

	int32 RestPoseVersion = -1;

	/** How far the can is raised to the filler cap, 0 to 1. 0 while a montage plays the pour. */
	float PourNow = 0.f;

	/** How far the gun is raised at a wall, 0 to 1. */
	float GunUpNow = 0.f;

	/** Last rotation of the right hand on the raised gun, in body component space, and whether the left hand was on it. */
	FQuat GunUpTurn = FQuat::Identity;
	bool bGunUpTwoHanded = false;

	/** How far the hands have moved onto the pushed object, 0 to 1. */
	float PushHandsNow = 0.f;

	/** Eased value of Inputs.AimShare. */
	float AimShareNow = 1.f;

	/**
	 * Last positions and rotations of the hands on the pushed object, in body component space. Kept so that the hands leave it
	 * from where they were.
	 */
	FVector PushRightHand = FVector::ZeroVector;
	FVector PushLeftHand = FVector::ZeroVector;
	FRotator PushRightTurn = FRotator::ZeroRotator;
	FRotator PushLeftTurn = FRotator::ZeroRotator;

	/** Last lean toward the pushed object, degrees. */
	float PushLean = 0.f;
};
