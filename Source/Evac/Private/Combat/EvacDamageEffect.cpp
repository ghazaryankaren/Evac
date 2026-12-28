#include "Combat/EvacDamageEffect.h"

#include "Combat/EvacDamageExecution.h"

UEvacDamageEffect::UEvacDamageEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayEffectExecutionDefinition Execution;
	Execution.CalculationClass = UEvacDamageExecution::StaticClass();
	Executions.Add(Execution);
}
