#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryContext.h"
#include "EvacEnvQueryContext_Target.generated.h"

/** Provides the target of the querying AI. Empty without a target, so a query that depends on it finds nothing. */
UCLASS(meta = (DisplayName = "Evac Enemy Target"))
class UEvacEnvQueryContext_Target final : public UEnvQueryContext
{
	GENERATED_BODY()

public:
	virtual void ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const override;
};
