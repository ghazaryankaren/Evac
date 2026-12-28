#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacBodyParts.h"
#include "Components/SceneComponent.h"
#include "Engine/NetSerialization.h"
#include "Vehicle/EvacTurretRules.h"
#include "EvacTurretComponent.generated.h"

class AEvacCharacter;
class AEvacSurvivorCharacter;
class AEvacVehicle;
class APlayerController;
class UAudioComponent;
class UEvacTurretDefinition;
class UInputAction;
class UPoseableMeshComponent;
class UStaticMeshComponent;
struct FCollisionQueryParams;
struct FHitResult;

/** What the other machines need to show the gun. */
USTRUCT()
struct FEvacTurretState
{
	GENERATED_BODY()

	/** Aim relative to the vehicle, each angle packed into 16 bits. */
	UPROPERTY()
	uint16 Yaw = 0;

	UPROPERTY()
	uint16 Pitch = 0;

	UPROPERTY()
	bool bFiring = false;
};

/** One shot, as fired on the gunner's machine. */
USTRUCT()
struct FEvacTurretShot
{
	GENERATED_BODY()

	/** Aim of the shot, packed as in FEvacTurretState. */
	UPROPERTY()
	uint16 Yaw = 0;

	UPROPERTY()
	uint16 Pitch = 0;

	/** Null for a miss or a hit on the world. */
	UPROPERTY()
	TObjectPtr<AEvacCharacter> Target;

	/** Where the shot ended, world space. */
	UPROPERTY()
	FVector_NetQuantize Place = FVector::ZeroVector;

	/** As the gunner saw it. */
	UPROPERTY()
	EEvacBodyPart Part = EEvacBodyPart::Torso;
};

/**
 * The component is the pivot and does not move; the gun mesh attached to it turns. The gunner's own machine fires at once and
 * reports every shot, and the server validates the reports before it applies damage. Other machines receive only the aim and
 * whether the gun is firing, and draw their own shots.
 */
UCLASS(ClassGroup = (Evac))
class UEvacTurretComponent final : public USceneComponent
{
	GENERATED_BODY()

public:
	UEvacTurretComponent();

	const UEvacTurretDefinition* GetDefinition() const
	{
		return Definition;
	}

	AEvacSurvivorCharacter* GetGunner() const;

	/**
	 * Null on machines that do not have it. A driver's character has no controller, because the player's controller possesses the
	 * vehicle.
	 */
	APlayerController* GetGunnerController() const;

	bool IsTriggerHeldHere() const
	{
		return bTriggerHeld;
	}

	static UEvacTurretComponent* FindMannedBy(const APlayerController* Player);

	/** 0 cold to 1 overheated, 0 without a gun. */
	UFUNCTION(BlueprintPure, Category = "Evac|Turret")
	static float GetTurretHeat(const APlayerController* Player);

	UFUNCTION(BlueprintPure, Category = "Evac|Turret")
	static bool IsTurretOverheated(const APlayerController* Player);

	/** The vehicle creates the two meshes. This sets their assets and placement from the definition. */
	void SetMeshes(UPoseableMeshComponent* InGun, UStaticMeshComponent* InPost);

	/** Server only. Called by UEvacTurretLinkComponent, or directly on the host. Ignored if From does not man the gun. */
	void AcceptAim(const APlayerController* From, const uint16 Yaw, const uint16 Pitch);

	/** Server only. The shot deals damage only if it could have come from this gun at this moment. */
	void AcceptShot(const APlayerController* From, const FEvacTurretShot& Shot);

	/** Server only. */
	void AcceptCeaseFire(const APlayerController* From);

	virtual void BeginPlay() override;
	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Broadcast on every machine, on the first tick after the change, see GetGunner. */
	FSimpleMulticastDelegate OnGunnerChanged;

private:
	AEvacVehicle* GetVehicle() const;

	/** Gunner's machine only. The barrel turns no faster than the mount can. */
	void AimAtCrosshair(const APlayerController* Player, const float DeltaTime);

	/** Every machine but the gunner's. On the server, also stops the fire of a gunner who has gone silent. */
	void FollowAim(const float DeltaTime);

	/** Gunner's machine only. Also false while the cursor is shown or after the match is over. */
	bool IsTriggerHeld(const APlayerController* Player);

	/** Fires and shows a shot on this machine. With bReport, on the gunner's machine, also reports it to the server. */
	void FireShot(const bool bReport);

	/** Shows it on this machine only. Hit is null for a miss. */
	void ShowShot(const FVector& Place, const FHitResult* Hit);

	/** Fades out the oldest shot sound if too many are playing. */
	void PlayShotSound(const bool bHasMuzzle);

	/** The vehicle and its occupants never stop a shot. False if nothing does. */
	bool TraceShot(FHitResult& OutHit, const FVector& InStart, const FVector& InEnd) const;

	/** Server only. Returns whether it hit an enemy. */
	bool HurtIfPlausible(AEvacSurvivorCharacter* Gunner, const FEvacTurretShot& Shot) const;

	/** Whether the gun points at the place on the server, and it is within range. */
	bool IsOnAim(const FVector& Place) const;

	/** Whether the hit is near the target, where the gun points, and with nothing solid in the way. */
	bool IsHitPossible(const AEvacCharacter* Target, const FVector& Place) const;

	/** Server only. For a shot that hit no character. */
	void StrikeThing(AEvacSurvivorCharacter* Gunner, const FEvacTurretShot& Shot) const;

	/** Both are server only. */
	void SetAimState(const uint16 Yaw, const uint16 Pitch);
	void SetFiringState(const bool bFiring);

	/** Gunner's machine only. Several times a second while the barrel moves. */
	void SendAim();

	/** Gunner's machine only. */
	void SendCeaseFire();

	void UpdateLook(const float DeltaTime);
	void UpdateGlow();

	/** Without a definition the meshes are cleared. */
	void ApplyDefinition();

	/** World space. */
	FVector GetAimDirection() const;

	/** Ignores its occupants too. */
	void IgnoreVehicle(FCollisionQueryParams& OutParams) const;

	void StartWithGunner(AEvacSurvivorCharacter* NewGunner);

	/** Empty: the vehicle has no gun. */
	UPROPERTY(EditAnywhere, Category = "Evac|Turret")
	TObjectPtr<const UEvacTurretDefinition> Definition;

	/**
	 * Must be in the mapping contexts of both the driver and the passenger. Its value is polled rather than bound, because a
	 * passenger's pawn is their character, which knows nothing about the gun.
	 */
	UPROPERTY(EditAnywhere, Category = "Evac|Turret")
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(Replicated)
	FEvacTurretState State;

	UPROPERTY(Transient)
	TObjectPtr<UPoseableMeshComponent> Gun;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Post;

	/** Oldest first. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> ShotSounds;

	TWeakObjectPtr<AEvacSurvivorCharacter> LastGunner;

	/** Aim of the barrel on this machine, relative to the vehicle. */
	FRotator Aim = FRotator::ZeroRotator;

	/** Heat as tracked on this machine. */
	FEvacTurretHeat Heat;

	bool bTriggerHeld = false;

	/** If the button was already down when this player became the gunner, it fires only after it has been released once. */
	bool bWaitForRelease = false;

	/** Gunner's machine only. Kept so that the end of the fire gets reported. */
	bool bWasFiring = false;

	/** World time of the next shot, s. */
	double NextShotTime = 0.0;

	/** Gunner's machine only. World time of the next aim report, s, and the last aim reported. */
	double NextAimReport = 0.0;
	uint16 SentYaw = 0;
	uint16 SentPitch = 0;

	/**
	 * Server only. How many shots the gunner may still fire, see FEvacShotRules::TakeShot, and the world time of the last one, s.
	 */
	float ShotBudget = 0.f;
	double LastShotTime = 0.0;

	/** Heat that the barrel material shows now. Below 0: none yet. */
	float ShownHeat = -1.f;

	float SpinSpeed = 0.f;
	float SpinAngle = 0.f;

	/** Rest transform of the barrel bone, in the space of the mesh. */
	FTransform BarrelRest = FTransform::Identity;
	bool bBarrelKnown = false;
};
