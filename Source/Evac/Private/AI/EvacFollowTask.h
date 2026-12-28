#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "EvacFollowTask.generated.h"

class AAIController;
class UStruct;

USTRUCT()
struct FEvacFollowTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AAIController> AIController = nullptr;
};

/** Makes the bot follow its player when there is nothing else to do: it stays within its follow distance and gives way to them. */
USTRUCT(meta = (DisplayName = "Evac Follow Leader", Category = "Evac|AI"))
struct FEvacFollowTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FEvacFollowTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
