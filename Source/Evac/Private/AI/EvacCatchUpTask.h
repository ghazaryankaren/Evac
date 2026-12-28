#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "EvacCatchUpTask.generated.h"

class AAIController;
class UStruct;

USTRUCT()
struct FEvacCatchUpTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AAIController> AIController = nullptr;

	/** Where the bot left behind is standing, and for how long. */
	FVector Anchor = FVector::ZeroVector;
	float StandingTime = 0.f;
};

/**
 * Teleports the bot to its player once it has been left behind for long enough, see UEvacBotDefinition::CatchUpDistance. A global
 * task, because the bot can be left behind in any state.
 */
USTRUCT(meta = (DisplayName = "Evac Catch Up With Leader", Category = "Evac|AI"))
struct FEvacCatchUpTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FEvacCatchUpTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};
