#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacSurvivorDefinition.generated.h"

class UAnimInstance;
class UAnimMontage;
class UCurveFloat;
class UEvacGrenadeDefinition;
class UMaterialInterface;
class USkeletalMesh;
class UTexture2D;

/** How to get up from a ragdoll that lies on one side of the body. */
USTRUCT(BlueprintType)
struct FEvacGetUp
{
	GENERATED_BODY()

	/** Empty: the body stands up at once. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Get Up")
	TObjectPtr<UAnimMontage> Montage;

	/** Where the pelvis lies on the floor in the first frame, in the body's component space. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Get Up")
	FVector2D Pelvis = FVector2D::ZeroVector;

	/** Yaw of the line from the pelvis to the head in the first frame, in the body's component space. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Get Up", meta = (Units = "deg"))
	float BodyYaw = 0.f;
};

/**
 * One playable survivor. Players and the bot share one character class, so a new survivor is a new asset rather than a new class;
 * enemies use the same data for their bodies. Every survivor is in every match, so the assets are hard references.
 */
UCLASS(BlueprintType, Const)
class UEvacSurvivorDefinition final : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Looks by the weapon's hold first, then by its slot. Null if there is no holster for it, or for a null weapon. */
	const FEvacHolster* FindHolster(const UEvacWeaponDefinition* Weapon) const;

	/** Looks by the weapon's hold first, then by its slot. Null means keep the unarmed layers. */
	TSubclassOf<UAnimInstance> FindArmedLayers(const UEvacWeaponDefinition* Weapon) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Survivor")
	FText DisplayName;

	/** The mesh that players see. The animation itself runs on the character's hidden body. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Survivor|Look")
	TObjectPtr<USkeletalMesh> VisibleMesh;

	/** By material slot of the visible mesh. A slot that is not listed keeps the mesh's own material. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Look")
	TMap<FName, TObjectPtr<UMaterialInterface>> OutfitMaterials;

	/**
	 * How the visible mesh follows the hidden body. Empty: it copies the pose bone by bone, for a mesh with the body's skeleton
	 * and proportions. Set: this animation blueprint retargets the pose, because a mesh with other proportions would stretch.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Animation")
	TSubclassOf<UAnimInstance> VisibleMeshAnimClass;

	/** The layers for empty hands. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Animation")
	TSubclassOf<UAnimInstance> LocomotionLayers;

	/** A slot that is not listed keeps the unarmed layers. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Animation")
	TMap<EEvacWeaponSlot, TSubclassOf<UAnimInstance>> ArmedLocomotionLayers;

	/** Same, by how the weapon is held. Checked before ArmedLocomotionLayers. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Animation")
	TMap<EEvacWeaponHold, TSubclassOf<UAnimInstance>> HoldLayers;

	/** On the visible mesh, by the slot of the weapon. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Equipment")
	TMap<EEvacWeaponSlot, FEvacHolster> Holsters;

	/** Same, by how the weapon is held. Checked before Holsters. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Equipment")
	TMap<EEvacWeaponHold, FEvacHolster> HoldHolsters;

	/** For the second long gun, on the other side of the back. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Equipment")
	TMap<EEvacWeaponHold, FEvacHolster> SecondHoldHolsters;

	/**
	 * Attaches a one-handed item to the right hand of the visible mesh instead of the body's. For a retargeted mesh, whose hand
	 * is a few centimeters off the body's, so that the item would float beside its fingers. Off for a mesh that copies the body.
	 * The rifle stays on the body's hand either way, because the body's IK puts the left hand on it.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Equipment")
	bool bHeldItemsOnVisibleHand = false;

	/** Transform of the body's hand relative to the visible one, applied before the item's offset. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Equipment", meta = (EditCondition = "bHeldItemsOnVisibleHand"))
	FTransform VisibleHandCorrection;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Survivor|UI")
	TObjectPtr<UTexture2D> Portrait;

	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Combat", meta = (ClampMin = "1"))
	float MaxHealth = 100.f;

	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Combat", meta = (ClampMin = "0.01", ClampMax = "1"))
	float ReviveHealthShare = 0.5f;

	/**
	 * Per second, of the maximum. Applies only to survivors on their feet, the bot included, and not to enemies. 0 turns it off.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Combat", meta = (ClampMin = "0", Units = "Percent"))
	float HealthRegenPercent = 1.f;

	/** Delay after a hit before the health starts to recover. 0: hits do not interrupt it. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Combat", meta = (ClampMin = "0", Units = "s"))
	float HealthRegenDelay = 0.f;

	/** The four hit reactions play only on a body without UEvacHitPhysicsComponent physics, which push it instead. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Combat")
	TObjectPtr<UAnimMontage> HitReactFront;

	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Combat")
	TObjectPtr<UAnimMontage> HitReactBack;

	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Combat")
	TObjectPtr<UAnimMontage> HitReactLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Combat")
	TObjectPtr<UAnimMontage> HitReactRight;

	/** Only for a body with no physics asset for a ragdoll. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Combat")
	TObjectPtr<UAnimMontage> DeathMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Combat")
	FEvacGetUp GetUpFromBack;

	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Combat")
	FEvacGetUp GetUpFromFront;

	/** One forward roll; the body turns to face the direction of the dodge. Empty: no dodge. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Dodge")
	TObjectPtr<UAnimMontage> DodgeMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Dodge")
	float DodgeDistance = 400.f;

	/** Speed multiplier over DodgeMoveTime, 1 on average. Empty: constant speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Dodge")
	TObjectPtr<UCurveFloat> DodgeSpeedCurve;

	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Dodge")
	float DodgeMoveTime = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Dodge")
	float DodgeInvulnerableTime = 0.35f;

	/** From the start of the dodge; the rest of the animation is cut. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Dodge")
	float DodgeRecoverTime = 0.8f;

	/** From the start of one dodge to the start of the next. */
	UPROPERTY(EditDefaultsOnly, Category = "Survivor|Dodge")
	float DodgeCooldown = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Survivor|Combat")
	TObjectPtr<const UEvacGrenadeDefinition> Grenade;
};
