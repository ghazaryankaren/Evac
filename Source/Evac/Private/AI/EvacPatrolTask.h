#pragma once

#include "CoreMinimal.h"
#include "AI/EvacAIAgent.h"
#include "StateTreeTaskBase.h"
#include "EvacPatrolTask.generated.h"

class AAIController;
class UStruct;

USTRUCT()
struct FEvacPatrolTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AAIController> AIController = nullptr;

	FEvacPatrolState State;
};

/** Runs FEvacPatrolState as a StateTree task. Never finishes on its own: the tree leaves the state. */
USTRUCT(meta = (DisplayName = "Evac Patrol", Category = "Evac|AI"))
struct FEvacPatrolTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FEvacPatrolTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
