#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacBlood.h"
#include "Combat/EvacBodyParts.h"
#include "Engine/DataAsset.h"
#include "EvacTurretDefinition.generated.h"

class UMaterialInterface;
class UNiagaraSystem;
class USkeletalMesh;
class USoundBase;
class UStaticMesh;

UCLASS(BlueprintType, Const)
class UEvacTurretDefinition final : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Turns as a whole around the pivot. Only the barrels spin on their own. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
	TObjectPtr<USkeletalMesh> Mesh;

	/** Replaces the mesh's material. Its scalar parameter Heat, 0 to 1, reddens the barrels. Empty: they never glow. */
	UPROPERTY(EditDefaultsOnly, Category = "Look")
	TObjectPtr<UMaterialInterface> GunMaterial;

	/**
	 * Relative to the pivot. Must point the barrel along the pivot's X and put its axis through the pivot, or shots leave at an
	 * angle.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Look")
	FTransform MeshOffset;

	UPROPERTY(EditDefaultsOnly, Category = "Look")
	FName MuzzleSocket = TEXT("Socket_Muzzle");

	/** None: nothing spins. */
	UPROPERTY(EditDefaultsOnly, Category = "Look")
	FName BarrelBone = TEXT("Bone_Barrel");

	/** In the space of the mesh. */
	UPROPERTY(EditDefaultsOnly, Category = "Look")
	FVector BarrelAxis = FVector(0.f, 1.f, 0.f);

	UPROPERTY(EditDefaultsOnly, Category = "Look", meta = (ClampMin = "0", Units = "DegreesPerSecond"))
	float BarrelSpinSpeed = 1500.f;

	/** Between the roof and the gun. Does not turn. */
	UPROPERTY(EditDefaultsOnly, Category = "Look")
	TObjectPtr<UStaticMesh> PostMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Look")
	TObjectPtr<UMaterialInterface> PostMaterial;

	/** Relative to the pivot. */
	UPROPERTY(EditDefaultsOnly, Category = "Look")
	FTransform PostOffset;

	/** In vehicle space. Shots start here. */
	UPROPERTY(EditDefaultsOnly, Category = "Place")
	FVector PivotLocation = FVector(0.f, 0.f, 280.f);

	/** To either side of the vehicle's nose. 180: all the way around. */
	UPROPERTY(EditDefaultsOnly, Category = "Aim", meta = (ClampMin = "0", ClampMax = "180", Units = "deg"))
	float YawLimit = 180.f;

	/** Keeps the barrel out of the roof. */
	UPROPERTY(EditDefaultsOnly, Category = "Aim", meta = (ClampMin = "-89", ClampMax = "0", Units = "deg"))
	float MinPitch = -15.f;

	UPROPERTY(EditDefaultsOnly, Category = "Aim", meta = (ClampMin = "0", ClampMax = "89", Units = "deg"))
	float MaxPitch = 45.f;

	UPROPERTY(EditDefaultsOnly, Category = "Aim", meta = (ClampMin = "1", Units = "DegreesPerSecond"))
	float TurnSpeed = 240.f;

	UPROPERTY(EditDefaultsOnly, Category = "Fire", meta = (ClampMin = "0.02", Units = "s"))
	float FireInterval = 0.07f;

	UPROPERTY(EditDefaultsOnly, Category = "Fire", meta = (ClampMin = "0"))
	float Damage = 20.f;

	/** Multipliers of Damage by body part. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fire")
	FEvacBodyPartDamage BodyParts;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fire", meta = (ClampMin = "0", Units = "cm"))
	float Range = 8000.f;

	/** Half angle of the cone. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fire", meta = (ClampMin = "0", Units = "deg"))
	float Spread = 1.2f;

	/** How much farther than the spread a hit may be from the reported aim for the server to accept it. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire|Server Check", meta = (ClampMin = "0", Units = "deg"))
	float AimTolerance = 8.f;

	/**
	 * The server also accepts a hit this far off the aim line, because the vehicle is in a slightly different place on the
	 * gunner's machine.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Fire|Server Check", meta = (ClampMin = "0", Units = "cm"))
	float PositionSlack = 300.f;

	UPROPERTY(EditDefaultsOnly, Category = "Heat", meta = (ClampMin = "0", Units = "s"))
	float OverheatSeconds = 5.f;

	UPROPERTY(EditDefaultsOnly, Category = "Heat", meta = (ClampMin = "0", Units = "s"))
	float CoolSeconds = 4.f;

	/** An overheated gun fires again once its heat drops to this share. */
	UPROPERTY(EditDefaultsOnly, Category = "Heat", meta = (ClampMin = "0", ClampMax = "1"))
	float CooledShare = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category = "Effects|Sound")
	TObjectPtr<USoundBase> ShotSound;

	UPROPERTY(EditDefaultsOnly, Category = "Effects|Sound", meta = (ClampMin = "0"))
	float ShotVolume = 0.6f;

	/** Maximum number of shot sounds at once. At this rate of fire they would pile up into noise. */
	UPROPERTY(EditDefaultsOnly, Category = "Effects|Sound", meta = (ClampMin = "1"))
	int32 MaxShotSounds = 4;

	/** These effects take the same parameters as those of EvacGameplayCueNotify_Shot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effects")
	TObjectPtr<UNiagaraSystem> MuzzleFlash;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effects")
	TObjectPtr<UNiagaraSystem> Tracer;

	UPROPERTY(EditDefaultsOnly, Category = "Effects")
	TObjectPtr<UNiagaraSystem> WorldImpact;

	UPROPERTY(EditDefaultsOnly, Category = "Effects")
	TObjectPtr<UNiagaraSystem> CharacterImpact;

	/** For a character that the shot wounds, instead of CharacterImpact. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effects")
	FEvacBlood Blood;

	/** One is picked at random, same for CharacterImpactSounds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effects|Sound")
	TArray<TObjectPtr<USoundBase>> WorldImpactSounds;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effects|Sound")
	TArray<TObjectPtr<USoundBase>> CharacterImpactSounds;
};
