#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacBodyParts.h"
#include "Engine/DataAsset.h"
#include "EvacWeaponDefinition.generated.h"

class UAnimMontage;
class UEvacMeleeComboDefinition;
class UEvacInteractionDefinition;
class UStreamableRenderAsset;
class UTexture2D;

/** The kind of weapon, which decides what the attack button does with it. */
UENUM(BlueprintType)
enum class EEvacWeaponSlot : uint8
{
	/** For example, the pipe wrench. */
	Melee,
	Firearm,
};

/** How a weapon is held. Decides the locomotion layers while it is in hand, its inventory place and its holster on the body. */
UENUM(BlueprintType)
enum class EEvacWeaponHold : uint8
{
	Tool,
	Rifle,
	Pistol,
	Shotgun,
};

/** Spare rounds are kept by type, so two weapons of the same type share them. */
UENUM(BlueprintType)
enum class EEvacAmmoType : uint8
{
	/** For tools. A firearm with no type set keeps its spare rounds apart from the typed ones. */
	None,
	Rifle,
	Pistol,
	Shells,
};

/** Where a survivor carries a holstered weapon: a bone or a socket of the visible mesh and an offset from it. */
USTRUCT(BlueprintType)
struct FEvacHolster
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Holster")
	FName Socket;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Holster")
	FTransform Offset;
};

/** Designers add a weapon as a new asset, with no code changes. */
UCLASS(MinimalAPI, BlueprintType, Const)
class UEvacWeaponDefinition final : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	bool HasSkeletalMesh() const;

	bool IsFirearm() const
	{
		return Slot == EEvacWeaponSlot::Firearm;
	}

	/** What the pellets add to the shot's cone, half-angle in degrees. 0 for a single bullet. */
	float GetPelletCone() const
	{
		return Pellets > 1 ? PelletSpread : 0.f;
	}

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	FText DisplayName;

	/** 96 x 32, white, because the HUD tints it. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<UTexture2D> HUDIcon;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	EEvacWeaponSlot Slot = EEvacWeaponSlot::Melee;

	/** The survivor's layers and holsters are looked up by hold first and by slot second. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	EEvacWeaponHold Hold = EEvacWeaponHold::Tool;

	/** A static mesh for tools, a skeletal mesh for guns. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (AllowedClasses = "/Script/Engine.StaticMesh,/Script/Engine.SkeletalMesh"))
	TObjectPtr<UStreamableRenderAsset> Mesh;

	/**
	 * How it lies on the floor, relative to the pickup. Used only for a mesh without bounds; any other is laid flat using them.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FTransform FloorOffset;

	/** How it sits in the survivor's holster, before the holster's own offset. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FTransform HolsterOffset;

	/** An instant press whose finish montage is the pickup animation. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<const UEvacInteractionDefinition> PickupInteraction;

	/** The bone or socket of the animated body that holds the weapon. The skeleton is the same for every survivor. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|In Hand")
	FName HandSocket = TEXT("hand_r");

	/** Measured from the body's animations. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|In Hand")
	FTransform HandOffset;

	/** Off for the rifle, because there is no sprint pose with a gun in both hands. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|In Hand")
	bool bCanSprint = true;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|In Hand")
	bool bTwoHanded = false;

	/**
	 * Where the left hand (bone hand_l) holds the weapon, relative to the right hand (bone hand_r) that carries it. Taken from
	 * the hand's place on the handguard in the hip hold pose; the body graph keeps the hand there in any pose.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|In Hand", meta = (EditCondition = "bTwoHanded"))
	FTransform LeftHandGrip;

	/** From the right shoulder to the muzzle with the gun held out to aim. If a wall is closer than that, the gun is held up. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm", meta = (ClampMin = "0", Units = "cm"))
	float MuzzleReach = 84.f;

	/** Additive recoil over any movement, played on every machine. Its notify plays the shot sound. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	TObjectPtr<UAnimMontage> FireMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	TObjectPtr<UAnimMontage> DryFireMontage;

	/** Additive, stretched to ReloadTime. Its notifies play the magazine sounds. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	TObjectPtr<UAnimMontage> ReloadMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	float ReloadTime = 2.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	int32 MagazineSize = 30;

	/**
	 * Where the spent cases fly out, in the space of the weapon's mesh. The case effect ejects along the Y axis of this
	 * transform. Set here because the mesh has no socket for it. At zero there are no cases.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Firearm")
	FTransform ShellEject = FTransform(FVector::ZeroVector);

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	EEvacAmmoType AmmoType = EEvacAmmoType::None;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm", meta = (ClampMin = "0"))
	int32 RoundsPerBox = 60;

	/** Spare rounds that come with a new weapon. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm", meta = (ClampMin = "0"))
	int32 StartingReserve = 90;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm", meta = (ClampMin = "0"))
	int32 MaxReserve = 180;

	/** How a survivor with the same firearm takes the rounds from one on the floor. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	TObjectPtr<const UEvacInteractionDefinition> LootAmmoInteraction;

	/** Applies while the trigger is held and also between two presses. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	float FireInterval = 0.1f;

	/** Off: one shot per press. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	bool bAutomatic = true;

	/** Per bullet, or per pellet. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	float FireDamage = 20.f;

	/** Multipliers of FireDamage by body part. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Firearm")
	FEvacBodyPartDamage BodyParts;

	/** Per shot. A shot costs one round regardless. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm", meta = (ClampMin = "1", ClampMax = "20"))
	int32 Pellets = 1;

	/** Half-angle of the cone around the shot's own direction. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm", meta = (ClampMin = "0", EditCondition = "Pellets > 1"))
	float PelletSpread = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Firearm")
	float Range = 5000.f;

	/** Half-angle of the cone from the hip. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	float HipSpread = 2.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	float AimSpread = 0.5f;

	/** Added to the hip spread at full running speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm|Spread", meta = (ClampMin = "0"))
	float MoveSpread = 2.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm|Spread", meta = (ClampMin = "0"))
	float AimMoveSpread = 0.8f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm|Spread", meta = (ClampMin = "0"))
	float SpreadPerShot = 0.25f;

	/** Degrees per second. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm|Spread", meta = (ClampMin = "0"))
	float SpreadRecovery = 5.f;

	/** Half-angle. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm|Spread", meta = (ClampMin = "0"))
	float MaxSpread = 7.f;

	/** Interpolation speed, higher is faster. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm|Spread", meta = (ClampMin = "1"))
	float SpreadFollowSpeed = 10.f;

	/** How many degrees beyond the spread a reported hit may be off the server's own view of the aim. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	float AimTolerance = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	float AimFieldOfView = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	float AimArmLength = 160.f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Firearm")
	float AimSpeedMultiplier = 0.55f;

	/** Null for a firearm. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Melee")
	TObjectPtr<const UEvacMeleeComboDefinition> MeleeCombo;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Melee")
	float MeleeDamage = 25.f;

	/** Play rate of the combo. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Melee")
	float MeleeSpeed = 1.f;
};
