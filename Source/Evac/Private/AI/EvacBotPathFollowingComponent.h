#pragma once

#include "CoreMinimal.h"
#include "Navigation/PathFollowingComponent.h"
#include "EvacBotPathFollowingComponent.generated.h"

class AEvacCharacter;
class AEvacSurvivorCharacter;
struct FHitResult;

/**
 * Path following that frees a bot stuck against something on its path: the bot sidesteps and then gets a new path, see
 * UEvacBotDefinition::BlockedSidestepDelay.
 */
UCLASS()
class UEvacBotPathFollowingComponent final : public UPathFollowingComponent
{
	GENERATED_BODY()

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnWayBlockedDelegate, AEvacCharacter* /*InTheWay*/);

public:
	virtual void OnRegister() override;

	/**
	 * Broadcast when the bot has been pushing for a while without getting anywhere. InTheWay is the character that blocks it, null
	 * for an object.
	 */
	FOnWayBlockedDelegate OnWayBlocked;

private:
	/** The engine calls it right before the input of the path reaches the character. */
	void OnPostProcessMove(UPathFollowingComponent* Component, FVector& InOutMoveInput);

	/** Returns the input to follow in this frame: Push itself, or the sidestep while one lasts. */
	FVector StepAsideIfBlocked(const FVector& Push);

	/**
	 * Starts a sidestep and returns its input, as strong as Push. Along is the direction in which the bot pushes, horizontal unit
	 * vector.
	 */
	FVector StartSidestep(const AEvacSurvivorCharacter* Bot, const FVector& Push, const FVector& Along, const FHitResult& Block,
		const float Duration);

	/** Restarts the count of how long the bot has not moved, from where and when it is now. */
	void RestartBlockedCount(const FVector& Location, const double Now);

	/** Ends the sidestep and has the path recalculated from where the bot stands. */
	void FinishSidestep();

	/**
	 * Returns the direction of the sidestep. Both it and InAlong are horizontal unit vectors. OutInTheWay is the character that
	 * blocks the bot there, null for an object.
	 */
	static FVector ChooseSidestep(const AEvacSurvivorCharacter* InBot, const FVector& InAlong, const FHitResult& InBlock,
		AEvacCharacter*& OutInTheWay);

	static bool IsStepBlocked(const AEvacSurvivorCharacter* InBot, const FVector& InStep, FHitResult& OutBlock);

	/** Where the bot stood when the count of not moving started, and the world time of that, s. Below 0: no count. */
	FVector BlockedAnchor = FVector::ZeroVector;
	double BlockedSince = -1.0;

	/** World time when path following last moved the bot, s. After a gap the count restarts. */
	double LastPathPushTime = -1.0;

	/** The sidestep: its direction, the world time when it ends, s, and whether the path has to be recalculated after it. */
	FVector SidestepDirection = FVector::ZeroVector;
	double SidestepUntil = -1.0;
	bool bRepathAfterSidestep = false;
};
