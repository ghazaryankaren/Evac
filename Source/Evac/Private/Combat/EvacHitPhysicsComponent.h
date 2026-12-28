#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvacHitPhysicsComponent.generated.h"

class UPhysicsControlComponent;
class USkeletalMeshComponent;

/**
 * Lets a hit push the body: the upper body of the animated mesh turns physical for a moment, held to the animation by springs.
 * The legs stay animated, so a hit on the run does not stop the feet, and no montage plays, so a reload is not interrupted.
 *
 * Every machine runs its own simulation from the replicated hit. It is purely cosmetic: nothing reads it back.
 */
UCLASS(ClassGroup = (Evac))
class UEvacHitPhysicsComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacHitPhysicsComponent();

	/** Needs a physics asset with a body at RootBone. */
	bool CanPlay() const;

	/** Does nothing if CanPlay is false or Direction is zero. Direction may have any length. Strength is 1 for a rifle bullet. */
	void PlayHit(const FVector& Point, const FVector& Direction, const float Strength);

	/**
	 * Turns the physics off immediately. Needed before a ragdoll, which must not fight these springs, and when getting into a
	 * seat.
	 */
	void Stop();

	bool IsPlaying() const
	{
		return bPlaying;
	}

	/** Returns the physics blend weight at Time after the last hit, 0 to 1: full for Hold, then fading out over Fade. */
	static float GetWeightAt(const float Time, const float Hold, const float Fade);

	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** A push waiting for its bone to become physical, one tick after the start. */
	struct FPush
	{
		FName Bone;

		/** Velocity change of the bone, in world space. */
		FVector Velocity;
	};

	/** The animated body mesh. Never null. */
	USkeletalMeshComponent* GetBody() const;

	/** Returns the bone of HitBones nearest to the line of the hit, or RootBone if none of them has a body. */
	FName FindHitBone(const USkeletalMeshComponent* Body, const FVector& Point, const FVector& Direction) const;

	void Start(USkeletalMeshComponent* Body);

	/**
	 * This bone and everything above it react to the hit; below it the animation is unaffected. Needs a body in the physics
	 * asset.
	 */
	UPROPERTY(EditAnywhere, Category = "Hit")
	FName RootBone = TEXT("spine_02");

	/** Bones that a hit can push. The one nearest to the line of the shot is used. */
	UPROPERTY(EditAnywhere, Category = "Hit")
	TArray<FName> HitBones = { TEXT("head"), TEXT("spine_05"), TEXT("spine_03"), TEXT("upperarm_l"), TEXT("upperarm_r"),
		TEXT("lowerarm_l"), TEXT("lowerarm_r") };

	/**
	 * Velocity change of the bone at Strength 1. At 600 with these springs the head goes back 12 to 20 cm and the chest 10 cm,
	 * and both are back within half a second.
	 */
	UPROPERTY(EditAnywhere, Category = "Hit", meta = (ForceUnits = "cm/s"))
	float PushSpeed = 600.f;

	UPROPERTY(EditAnywhere, Category = "Hit")
	float SpringStrength = 4.f;

	/** Damping ratio of the springs; at 1 they do not overshoot. */
	UPROPERTY(EditAnywhere, Category = "Hit")
	float SpringDamping = 0.8f;

	/** The physics keeps its full weight for this long after a hit. */
	UPROPERTY(EditAnywhere, Category = "Hit", meta = (Units = "s"))
	float HoldTime = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Hit", meta = (Units = "s"))
	float FadeTime = 0.35f;

	/** Created on the first hit. */
	UPROPERTY(Transient)
	TObjectPtr<UPhysicsControlComponent> Control;

	TArray<FPush> Pushes;
	bool bPlaying = false;
	float TimeSinceHit = 0.f;
};
