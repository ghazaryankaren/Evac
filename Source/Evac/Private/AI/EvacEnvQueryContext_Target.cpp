#include "AI/EvacEnvQueryContext_Target.h"

#include "AI/EvacAIController.h"
#include "Characters/EvacCharacter.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Actor.h"
#include "GameFramework/Pawn.h"

void UEvacEnvQueryContext_Target::ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const
{
	const APawn* Pawn = Cast<APawn>(QueryInstance.Owner.Get());
	const AEvacAIController* Controller = IsValid(Pawn) ? Cast<AEvacAIController>(Pawn->GetController()) : nullptr;
	if (AActor* Target = IsValid(Controller) ? Controller->GetTarget() : nullptr)
	{
		UEnvQueryItemType_Actor::SetContextHelper(ContextData, Target);
	}
}
