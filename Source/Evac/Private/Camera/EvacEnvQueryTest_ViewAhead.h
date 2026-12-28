#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryTest.h"
#include "EvacEnvQueryTest_ViewAhead.generated.h"

/** Keeps the points that have a clear view for some distance in the direction the querier aims. */
UCLASS(meta = (DisplayName = "Evac: Clear View Ahead"))
class UEvacEnvQueryTest_ViewAhead final : public UEnvQueryTest
{
	GENERATED_BODY()

public:
	explicit UEvacEnvQueryTest_ViewAhead(const FObjectInitializer& ObjectInitializer);

	virtual void RunTest(FEnvQueryInstance& QueryInstance) const override;
	virtual FText GetDescriptionTitle() const override;
	virtual FText GetDescriptionDetails() const override;

private:
	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (ClampMin = "0", Units = "cm"))
	float ClearDistance = 600.f;
};
