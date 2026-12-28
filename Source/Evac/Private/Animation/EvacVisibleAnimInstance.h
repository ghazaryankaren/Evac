#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "EvacVisibleAnimInstance.generated.h"

class USkeletalMesh;

/** One foot of the visible model, in its component space. */
USTRUCT(BlueprintType)
struct FEvacVisibleFoot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Evac|Feet")
	FVector Ankle = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Evac|Feet")
	FRotator Foot = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Evac|Feet")
	FRotator Toes = FRotator::ZeroRotator;
};

/**
 * For a visible model that copies the pose of the hidden body through a retarget. Its proportions differ, so after the retarget
 * its hands miss whatever the body's hands are holding, and its feet sink into the floor or float above it. This instance gives
 * the model's graph the positions of the body's hands and feet for a Two Bone IK after the retarget, along with the IK weights.
 */
UCLASS()
class UEvacVisibleAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** In component space. */
	struct FFootBones
	{
		FTransform Ankle;
		FTransform Toes;
	};

	virtual void NativeUpdateAnimation(const float DeltaSeconds) override;

	/**
	 * Returns the transform for the model's foot that makes its sole stand like the body's. Everything is in component space:
	 * both models stand on the same floor and face the same way. Kept apart from the instance so that tests can check it.
	 *
	 * @param BodyRef The body's foot in its reference pose, with the sole flat.
	 * @param ExtraSole How much thicker the model's sole is than the body's under the toe joint.
	 */
	static FEvacVisibleFoot GetFootFor(const FFootBones& Body, const FFootBones& BodyRef, const FFootBones& OwnRef, const float ExtraSole);

	/**
	 * Returns how much a leg follows the body's foot, 0 to 1. In a tightly folded leg, a small move of the ankle swings the knee
	 * far, so such a leg is left to the retarget. Fold is the distance from the hip to the ankle as a share of the leg's length,
	 * 1 for a straight leg.
	 */
	static float GetFeetWeightFor(const float Fold);

private:
	/** Reference poses of one mesh's feet, left then right. */
	struct FRefFeet
	{
		/** Does nothing if they are already from this mesh, or for null. */
		void Read(const USkeletalMesh* InMesh);

		TWeakObjectPtr<const USkeletalMesh> Mesh;

		/** The ankles and the toe joints, in component space. */
		FTransform Foot[2];
		FTransform Toes[2];
	};

	/** In this model's component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Hands", meta = (AllowPrivateAccess = "true"))
	FVector BodyLeftHand = FVector::ZeroVector;

	/** In this model's component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Hands", meta = (AllowPrivateAccess = "true"))
	FVector BodyRightHand = FVector::ZeroVector;

	/** How much the model's hands follow the body's, 0 to 1: as much as those are holding a weapon or a pushed object. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Hands", meta = (AllowPrivateAccess = "true"))
	float BodyHandsAlpha = 0.f;

	/** Target of the left ankle, in this model's component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Feet", meta = (AllowPrivateAccess = "true"))
	FVector BodyLeftFoot = FVector::ZeroVector;

	/** Target of the right ankle, in this model's component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Feet", meta = (AllowPrivateAccess = "true"))
	FVector BodyRightFoot = FVector::ZeroVector;

	/** In this model's component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Feet", meta = (AllowPrivateAccess = "true"))
	FRotator BodyLeftFootRotation = FRotator::ZeroRotator;

	/** In this model's component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Feet", meta = (AllowPrivateAccess = "true"))
	FRotator BodyRightFootRotation = FRotator::ZeroRotator;

	/** In this model's component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Feet", meta = (AllowPrivateAccess = "true"))
	FRotator BodyLeftToesRotation = FRotator::ZeroRotator;

	/** In this model's component space. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Feet", meta = (AllowPrivateAccess = "true"))
	FRotator BodyRightToesRotation = FRotator::ZeroRotator;

	/** 0 to 1. The more folded leg decides for both. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Feet", meta = (AllowPrivateAccess = "true"))
	float BodyFeetAlpha = 0.f;

	/** How much thicker this model's sole is than the body's under the toe joint. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Feet", meta = (Units = "cm"))
	float SoleLift = 2.4f;

	FRefFeet BodyRef;
	FRefFeet OwnRef;
};
