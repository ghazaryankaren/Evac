#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EvacMenuSurvivor.generated.h"

class UAnimSequenceBase;
class UEvacSurvivorDefinition;
class UEvacWeaponDefinition;
class UMeshComponent;
class USceneComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
struct FEvacSurvivorLook;

USTRUCT(BlueprintType)
struct FEvacMenuItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	TObjectPtr<const UEvacWeaponDefinition> Weapon;

	/** If false, the weapon is on the holster the game would put it on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	bool bInHand = false;
};

/**
 * A survivor standing in the scene behind the main menu and the lobby. Uses the same data asset and the same setup as the
 * character: a hidden body loops a recorded pose, the visible mesh follows it, and the weapons are in hand or on their holsters.
 * Not a character, because the menus have no pawns and need no movement.
 */
UCLASS()
class AEvacMenuSurvivor final : public AActor
{
	GENERATED_BODY()

public:
	AEvacMenuSurvivor();

	virtual void OnConstruction(const FTransform& Transform) override;

	USkeletalMeshComponent* GetBody() const
	{
		return Body;
	}
	USkeletalMeshComponent* GetVisibleMesh() const
	{
		return VisibleMesh;
	}

	/** Null if the property is not set. */
	const UEvacSurvivorDefinition* GetSurvivor() const
	{
		return Survivor;
	}

	/**
	 * Returns how strongly the animation pulls the visible mesh's hands to the body's: 1 with a two-handed weapon in hand, 0
	 * otherwise. The mesh has its own proportions, so without this its hands would miss the weapon.
	 */
	float GetBodyHandsWeight() const;

protected:
	virtual void BeginPlay() override;

private:
	/** Sets the meshes, the outfit, the pose and the weapons from the properties. */
	void Apply();

	/** Sets the mesh of the hidden body and loops the pose on it. */
	void ApplyPose();

	FEvacSurvivorLook GetLook() const;

	/** Recreates the weapons and attaches them where the game would. They are not saved with the map. */
	void RefreshItems();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Menu", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<const UEvacSurvivorDefinition> Survivor;

	/** Mesh of the hidden body. It is the character's, because all the game's animations are made for its skeleton. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Menu", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMesh> BodyMesh;

	/** The stance looped on the body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Menu", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnimSequenceBase> Pose;

	/** Start position in the pose. Different values keep two survivors from breathing in sync. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Menu", meta = (AllowPrivateAccess = "true", ClampMin = "0", Units = "s"))
	float PoseStartTime = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Menu", meta = (AllowPrivateAccess = "true"))
	TArray<FEvacMenuItem> Items;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Menu")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Menu")
	TObjectPtr<USkeletalMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Menu")
	TObjectPtr<USkeletalMeshComponent> VisibleMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMeshComponent>> ItemVisuals;
};
