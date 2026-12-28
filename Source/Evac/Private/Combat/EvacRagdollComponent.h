#pragma once

#include "CoreMinimal.h"
#include "Animation/PoseSnapshot.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "Engine/TimerHandle.h"
#include "EvacRagdollComponent.generated.h"

class AEvacCharacter;
class UAnimMontage;
class USkeletalMeshComponent;
struct FEvacGetUp;

/** Where a fallen body came to rest. Decided by the server, so the body lies in the same place for everyone. */
USTRUCT()
struct FEvacBodyRest
{
	GENERATED_BODY()

	/** Changes with every new rest; 0 means none. */
	UPROPERTY()
	uint8 Serial = 0;

	UPROPERTY()
	bool bFaceUp = true;

	/** Capsule location under the body, with the yaw chosen so that the get-up from this side starts where the body lies. */
	UPROPERTY()
	FVector_NetQuantize10 ActorLocation = FVector::ZeroVector;

	UPROPERTY()
	float ActorYaw = 0.f;

	/** The pose as local bone transforms, in the bone order of the animated body and relative to the capsule above. */
	UPROPERTY()
	TArray<FTransform> LocalTransforms;
};

DECLARE_MULTICAST_DELEGATE(FOnLaidDownDelegate);
DECLARE_MULTICAST_DELEGATE(FOnFrozenDelegate);

/**
 * Runs ragdoll physics on the animated body on every machine. When the character is a survivor, who can get up again, the server
 * lays the body down and replicates its pose, and each machine shows that pose instead of its own physics. This way the body lies
 * in the same place for everyone, and the reviver's hands land on the chest.
 */
UCLASS()
class UEvacRagdollComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacRagdollComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * Must be called on every machine. With bLayDown, for someone who can get up again, the server lays the body down once it is
	 * still and shares the pose. Without it, every machine freezes its own body for good. Returns false if the body has no
	 * physics asset.
	 */
	bool StartRagdoll(const bool bLayDown);

	/**
	 * Must be called on every machine. With bGetUp, a body that was laid down plays the get-up for the side it lies on. Returns
	 * the montage that plays, null if the body just stands up.
	 */
	UAnimMontage* StopRagdoll(const bool bGetUp);

	bool IsRagdolling() const
	{
		return bRagdolling;
	}

	/** Whether the body was laid down: its frozen pose is shown and the capsule is under it. */
	bool IsShowingRestPose() const
	{
		return bShowingRestPose;
	}

	const FPoseSnapshot& GetRestPose() const
	{
		return RestPose;
	}

	int32 GetRestPoseVersion() const
	{
		return RestPoseVersion;
	}

	/**
	 * Finds where a reviver kneels: the chest on the floor in world space and the yaw across the body. Returns false unless the
	 * body was laid down.
	 */
	bool TryGetChest(FVector& OutLocation, float& OutAcrossYaw) const;

	/** Broadcast on every machine once the body lies where the server laid it. */
	FOnLaidDownDelegate OnLaidDown;

	/** Broadcast on every machine, at its own time, when the body of someone who does not get up has come to rest. */
	FOnFrozenDelegate OnFrozen;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	AEvacCharacter* GetCharacter() const;

	/** The animated body mesh, null without one. */
	USkeletalMeshComponent* GetBody() const;

	/** Returns the get-up for a body lying on its back or on its front, or null if it has none. */
	const FEvacGetUp* FindGetUp(const bool bFaceUp) const;

	/** Server only. Lays the body down once it is still or time runs out. */
	void CheckSettled();

	/** Freezes a dead enemy once it lies still or time runs out. Otherwise its joints would keep it twitching forever. */
	void CheckStill();

	/** Keeps the body in its current pose for good, with no physics or animation. */
	void Freeze();

	/** Makes the animation show this pose and turns the physics off. */
	void ShowRestPose(const TArray<FTransform>& LocalTransforms);

	/** Applies the pose immediately, to avoid one frame of the old physics pose on the moved component. */
	void RefreshPose() const;

	/** Server only. A body under a vehicle is laid down beside it. */
	void LayDown();

	/** Every machine. */
	void ApplyRest();

	UFUNCTION()
	void OnRep_Rest();

	/** Turns the body's physics on, or returns it to the animation at its place under the capsule. */
	void SetPhysics(const bool bOn);

	/** Returns the component-space transform of a bone in the frozen pose. Identity if the pose does not have the bone. */
	FTransform GetRestComponentTransform(const int32 BoneIndex) const;

	/** The body counts as still after a few checks in a row below this speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Ragdoll", meta = (ClampMin = "0", Units = "cm/s"))
	float SettleSpeed = 15.f;

	/** The body is laid down after this long no matter what, for example when it is sliding down stairs. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Ragdoll", meta = (ClampMin = "0.5", Units = "s"))
	float MaxSettleTime = 4.f;

	/** The bone that marks the chest a reviver pushes on. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Ragdoll")
	FName ChestBone = TEXT("spine_04");

	UPROPERTY(Transient, ReplicatedUsing = OnRep_Rest)
	FEvacBodyRest Rest;

	/** The pose of Rest in the form the animation uses. */
	FPoseSnapshot RestPose;
	int32 RestPoseVersion = 0;

	/** Serial of the rest this machine already shows. */
	uint8 AppliedSerial = 0;

	bool bRagdolling = false;
	bool bShowingRestPose = false;
	double RagdollStartTime = 0.0;
	int32 StillChecks = 0;

	/** Locations of the bones watched by CheckStill, as of its last check. */
	TArray<FVector> LastBonePlaces;

	/** Runs CheckSettled or CheckStill while the body is physical. */
	FTimerHandle SettleTimerHandle;
};
