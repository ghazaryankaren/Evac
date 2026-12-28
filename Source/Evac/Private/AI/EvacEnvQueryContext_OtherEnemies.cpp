#include "AI/EvacEnvQueryContext_OtherEnemies.h"

#include "AIController.h"
#include "Characters/EvacEnemyCharacter.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Point.h"
#include "Navigation/PathFollowingComponent.h"

namespace
{
	/**
	 * Where it stands, and also where it is going: two enemies that look for a place at the same time would otherwise both walk to the best
	 * one. A walker counts where it stands too, because the others may be blocking its way.
	 */
	void AddPlacesOf(const AEvacEnemyCharacter* Enemy, TArray<FVector>& OutPlaces)
	{
		if (!IsValid(Enemy))
		{
			return;
		}
		OutPlaces.Add(Enemy->GetActorLocation());
		const AAIController* Controller = Cast<AAIController>(Enemy->GetController());
		const UPathFollowingComponent* Path = IsValid(Controller) ? Controller->GetPathFollowingComponent() : nullptr;
		if (IsValid(Path) && Path->GetStatus() == EPathFollowingStatus::Moving)
		{
			OutPlaces.Add(Path->GetPathDestination());
		}
	}
}

void UEvacEnvQueryContext_OtherEnemies::ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const
{
	const AActor* Querier = Cast<AActor>(QueryInstance.Owner.Get());
	TArray<FVector> Places;
	for (const AEvacEnemyCharacter* Enemy : AEvacEnemyCharacter::FindAll(Querier))
	{
		if (Enemy != Querier && !Enemy->IsDead())
		{
			AddPlacesOf(Enemy, Places);
		}
	}
	if (Places.Num() > 0)
	{
		UEnvQueryItemType_Point::SetContextHelper(ContextData, Places);
	}
}
