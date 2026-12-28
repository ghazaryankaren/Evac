#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvacAIDefinition.generated.h"

class UBehaviorTree;
class UEnvQuery;
class UStateTree;

/** Base data of the enemies and the survivors' bot. */
UCLASS(Abstract, BlueprintType, Const)
class UEvacAIDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Behavior")
	TObjectPtr<UStateTree> Behavior;

	/**
	 * Runs instead of the StateTree when set. The brutes use one: they have a few simple actions that interrupt each other when a
	 * blackboard value changes, which decorators handle on their own. The gunners and the bot have long states with their own
	 * memory, which suit a StateTree better.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "AI|Behavior")
	TObjectPtr<UBehaviorTree> BehaviorTree;

	/** A new target is spotted within this distance. */
	UPROPERTY(EditDefaultsOnly, Category = "AI|Senses")
	float SightRadius = 2000.f;

	/** A target already spotted stays in sight within this distance. */
	UPROPERTY(EditDefaultsOnly, Category = "AI|Senses")
	float LoseSightRadius = 2500.f;

	UPROPERTY(EditDefaultsOnly, Category = "AI|Senses")
	float VisionHalfAngle = 70.f;

	/** Gunshots and blasts are heard within this distance. */
	UPROPERTY(EditDefaultsOnly, Category = "AI|Senses")
	float HearingRange = 3000.f;

	UPROPERTY(EditDefaultsOnly, Category = "AI|Senses")
	float ForgetTargetTime = 8.f;

	/** A target unseen for this long is dropped for another one in plain view, s. Should be shorter than ForgetTargetTime. */
	UPROPERTY(EditDefaultsOnly, Category = "AI|Senses", meta = (ClampMin = "0.0"))
	float SwitchTargetTime = 1.f;

	/** Delay between spotting a target and the first shot, s. Gives the target time to notice the threat. */
	UPROPERTY(EditDefaultsOnly, Category = "AI|Combat", meta = (ClampMin = "0.0"))
	float ReactionTime = 0.6f;

	/** Added to the weapon's spread, so AI misses more than a player with the same weapon. */
	UPROPERTY(EditDefaultsOnly, Category = "AI|Combat", meta = (ClampMin = "0.0"))
	float AimError = 3.f;

	/** Multiplies the weapon's damage for this AI only: players use the same weapon data. */
	UPROPERTY(EditDefaultsOnly, Category = "AI|Combat", meta = (ClampMin = "0.0"))
	float DamageMultiplier = 1.f;

	/** A melee fighter swings and a shooter fires within this distance. */
	UPROPERTY(EditDefaultsOnly, Category = "AI|Combat")
	float AttackRange = 150.f;

	/** A shooter keeps about this far from its target. */
	UPROPERTY(EditDefaultsOnly, Category = "AI|Combat")
	float PreferredRange = 900.f;

	/**
	 * EQS query that picks where a shooter stands in a fight. Runs every RepositionInterval, and more often while the target is
	 * out of sight. When empty, the shooter only closes in and backs off.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "AI|Combat")
	TObjectPtr<UEnvQuery> CombatPositionQuery;

	UPROPERTY(EditDefaultsOnly, Category = "AI|Combat", meta = (ClampMin = "0.5"))
	float RepositionInterval = 4.f;
};
