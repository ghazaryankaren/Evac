#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryContext.h"
#include "EvacEnvQueryContext_Leader.generated.h"

/** Provides the player that the querying bot follows. Empty for an enemy. */
UCLASS(meta = (DisplayName = "Evac Bot Leader"))
class UEvacEnvQueryContext_Leader final : public UEnvQueryContext
{
	GENERATED_BODY()

public:
	virtual void ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const override;
};
