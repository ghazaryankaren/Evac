#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryGenerator.h"
#include "EvacEnvQueryGenerator_LeanOut.generated.h"

/**
 * Generates the points where leaning out would put the querier's view, one to the left and one to the right. Only behind cover,
 * when something close blocks the view straight ahead. A side with a wall in the way has no point.
 */
UCLASS(meta = (DisplayName = "Evac: Lean Out Points"))
class UEvacEnvQueryGenerator_LeanOut final : public UEnvQueryGenerator
{
	GENERATED_BODY()

public:
	explicit UEvacEnvQueryGenerator_LeanOut(const FObjectInitializer& ObjectInitializer);

	virtual void GenerateItems(FEnvQueryInstance& QueryInstance) const override;
	virtual FText GetDescriptionTitle() const override;
	virtual FText GetDescriptionDetails() const override;

private:
	/** Anything closer than this blocks the view straight ahead. */
	UPROPERTY(EditDefaultsOnly, Category = "Generator", meta = (ClampMin = "0", Units = "cm"))
	float CoverDistance = 190.f;
};
