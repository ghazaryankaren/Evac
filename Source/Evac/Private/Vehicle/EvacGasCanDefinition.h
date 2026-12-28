#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvacGasCanDefinition.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USoundBase;
class UEvacInteractionDefinition;

UCLASS(BlueprintType, Const)
class UEvacGasCanDefinition final : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/**
	 * Gets the pose of a pour driven by the arms, InElapsed into a hold that lasts InHold.
	 *
	 * @param OutCanUp How far the can is raised, 0 hanging at the side to 1 pouring.
	 * @param OutLeftHand Weight of the left hand's placement, 0 free to 1.
	 * @param OutLeftAtCap Where the left hand is placed, 0 on the can to 1 on the fuel cap.
	 */
	void GetPourWeights(const float InElapsed, const float InHold, float& OutCanUp, float& OutLeftHand, float& OutLeftAtCap) const;

	/** 0 to 1. The fuel flows from the moment the can is up at the cap until it starts to come down. */
	float GetPouredShare(const float Elapsed, const float Hold) const;

	/** All four are in world space. */
	FTransform GetPourBone(const FVector& Cap, const float FacingYaw) const;
	FTransform GetPourHand(const FVector& Cap, const float FacingYaw) const;
	FVector GetPourLeftHandOnCan(const FVector& Cap, const float FacingYaw) const;
	FVector GetPourLeftHandAtCap(const FVector& Cap, const float FacingYaw) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("EvacGasCanDefinition"), GetFName());
	}

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gas Can")
	TObjectPtr<USkeletalMesh> Mesh;

	/** An instant press. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can")
	TObjectPtr<const UEvacInteractionDefinition> PickupInteraction;

	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Carrying", meta = (ClampMin = "0.1", ClampMax = "1"))
	float CarrySpeedMultiplier = 0.75f;

	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Carrying")
	FName HandBone = TEXT("hand_r");

	/** Taken from the first frame of the pouring animations, so that the carry pose and the start of the pouring match. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Carrying")
	FTransform HandOffset;

	/** Only the first frame is used, for how the can hangs in the hand. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Carrying")
	TObjectPtr<UAnimSequence> PourAnimation;

	/** Sped up to fit the hold. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring")
	TObjectPtr<USoundBase> PourSound;

	/** How long after the hold begins the left hand reaches the cap. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring", meta = (ClampMin = "0.05", Units = "s"))
	float PourReachCapTime = 0.5f;

	/** After the hold has begun. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring", meta = (ClampMin = "0", Units = "s"))
	float PourLiftStartTime = 0.9f;

	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring", meta = (ClampMin = "0.05", Units = "s"))
	float PourLiftTime = 0.9f;

	/** At the end of the hold. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring", meta = (ClampMin = "0.05", Units = "s"))
	float PourLowerTime = 0.9f;

	/** Relative to the can's root, in the first frame of PourAnimation. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring")
	FTransform CarriedBone;

	/** The point that goes to the fuel cap, in the space of the can's bone. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring")
	FVector PourSpout = FVector::ZeroVector;

	/** Relative to the pourer's facing: X ahead, toward the cap. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring")
	FRotator PourBoneRotation = FRotator::ZeroRotator;

	/** Relative to the cap, from the pourer's point of view: X ahead, Y right, Z up. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring")
	FVector PourSpoutOffset = FVector::ZeroVector;

	/** In the space of the can's bone. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring")
	FVector PourLeftGrip = FVector::ZeroVector;

	/** Where the left hand opens the cap, relative to the cap as the pourer faces it. */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring")
	FVector PourCapHand = FVector::ZeroVector;

	/**
	 * How far to lean toward the cap while the can is up. The capsule stops at the side of the vehicle, and the arms alone do not
	 * reach the cap.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Gas Can|Pouring", meta = (ClampMin = "0", ClampMax = "45", Units = "deg"))
	float PourLean = 20.f;
};
