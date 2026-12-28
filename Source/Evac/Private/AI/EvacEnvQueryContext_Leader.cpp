#include "AI/EvacEnvQueryContext_Leader.h"

#include "AI/EvacBotController.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Actor.h"
#include "GameFramework/Pawn.h"

void UEvacEnvQueryContext_Leader::ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const
{
	const APawn* Pawn = Cast<APawn>(QueryInstance.Owner.Get());
	const AEvacBotController* Controller = IsValid(Pawn) ? Cast<AEvacBotController>(Pawn->GetController()) : nullptr;
	if (AEvacSurvivorCharacter* Leader = IsValid(Controller) ? Controller->GetLeader() : nullptr)
	{
		UEnvQueryItemType_Actor::SetContextHelper(ContextData, Leader);
	}
}
