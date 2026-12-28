#include "AI/EvacAIDefinition.h"

#include "BehaviorTree/BehaviorTree.h"
#include "StateTree.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacAIDefinition"

#if WITH_EDITOR
EDataValidationResult UEvacAIDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!IsValid(Behavior) && !IsValid(BehaviorTree))
	{
		Context.AddError(LOCTEXT("NoBehavior", "AI has neither a StateTree nor a behavior tree, it would only stand."));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
