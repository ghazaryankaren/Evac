#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacCombatTypes.h"
#include "GameplayEffectExecutionCalculation.h"
#include "EvacDamageExecution.generated.h"

/**
 * Turns the damage of one hit into the target's Damage attribute. The damage comes from the attacker's data (set by caller). This
 * is the only place that decides how much of it gets through.
 */
UCLASS()
class UEvacDamageExecution final : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	/** Returns how much of a hit's damage gets through, never below zero. The blood effect uses this rule too. */
	static float CalculateDamage(const float HitDamage, const FEvacHitConditions& Conditions);

	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};
