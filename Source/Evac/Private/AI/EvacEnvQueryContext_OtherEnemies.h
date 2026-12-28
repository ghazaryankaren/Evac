#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryContext.h"
#include "EvacEnvQueryContext_OtherEnemies.generated.h"

/**
 * Provides the places taken by the other living enemies: where each of them stands and where it is going. Empty for the last one, and
 * the engine then skips a test against this context.
 */
UCLASS(meta = (DisplayName = "Evac Other Enemies"))
class UEvacEnvQueryContext_OtherEnemies final : public UEnvQueryContext
{
	GENERATED_BODY()

public:
	virtual void ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const override;
};
