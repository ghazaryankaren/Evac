#pragma once

#include "CoreMinimal.h"
#include "Abilities/Tasks/AbilityTask.h"
#include "EvacAbilityTask_WalkTo.generated.h"

class AEvacSurvivorCharacter;
class UGameplayAbility;

/** bArrived is also true when the walk ends close enough to carry on from there. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWalkToCompleteDelegate, bool, bArrived);

/**
 * Walks the character to a spot through movement input, as if the player pushed the stick, so the moves are predicted and sent
 * like any others. The owner's machine does the walking; the server only waits for the character to arrive.
 */
UCLASS()
class UEvacAbilityTask_WalkTo final : public UAbilityTask
{
	GENERATED_BODY()

public:
	UEvacAbilityTask_WalkTo();

	/** Location is the center of the capsule, world space. Yaw is the world yaw to face there. */
	static UEvacAbilityTask_WalkTo* WalkTo(UGameplayAbility* OwningAbility, const FVector& Location, const float Yaw, const float MaxTime);

	/**
	 * Walks through these corners first, see UEvacInteractableComponent::GetWayRound. MaxTime grows with the length of the path.
	 */
	void GoRound(const TArray<FVector>& InCorners);

	virtual void Activate() override;
	virtual void TickTask(const float DeltaTime) override;
	virtual void OnDestroy(const bool bInOwnerFinished) override;

	/**
	 * Returns the stick input, 0 to 1: Pace until braking covers the rest of Distance, then 0. Braking is the deceleration
	 * without input, cm/s^2.
	 */
	static float GetPush(const float Distance, const float Speed, const float Braking, const float Pace);

	/** Broadcast once. */
	UPROPERTY(BlueprintAssignable, Category = "Evac|Interaction")
	FOnWalkToCompleteDelegate OnDone;

	/** How close counts as arrived, cm. A montage warped to the spot covers the rest. */
	static constexpr float ArriveDistance = 12.f;

	/** A walk that gives up no farther than this from the spot still counts as arrived, cm. */
	static constexpr float NearEnough = 45.f;

	/** The walk gives up after standing still for this long, s. */
	static constexpr float HeldTime = 0.6f;

	static constexpr float ArriveAngle = 8.f;

	/** Fixed, regardless of the character's max speed, cm/s. */
	static constexpr float WalkSpeed = 185.f;

private:
	/** Removes the corners that the character has reached or passed. */
	void PassCorners();

	/** Also gives up when the character is stuck or out of time. */
	void WalkToCorner(const float DeltaTime);

	/** Only the first call has an effect. */
	void Finish(const bool bArrived);

	UPROPERTY()
	TObjectPtr<AEvacSurvivorCharacter> Character;

	TArray<FVector> Corners;

	/** Center of the capsule, world space. */
	FVector Spot = FVector::ZeroVector;

	float SpotYaw = 0.f;
	float TimeLeft = 0.f;
	float StandingTime = 0.f;
	bool bDone = false;
};
