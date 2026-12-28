#pragma once

#include "CoreMinimal.h"
#include "AI/EvacAIAgent.h"
#include "StateTreeTaskBase.h"
#include "EvacSearchTask.generated.h"

class AAIController;
class UStruct;

USTRUCT()
struct FEvacSearchTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AAIController> AIController = nullptr;

	/** How long the enemy looks around before it stands down. */
	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.0"))
	float LookAroundTime = 5.f;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.1"))
	float TurnInterval = 1.5f;

	FEvacSearchState State;
};

/** Runs FEvacSearchState as a StateTree task. Succeeds once the enemy has found nobody and stood down. */
USTRUCT(meta = (DisplayName = "Evac Search", Category = "Evac|AI"))
struct FEvacSearchTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FEvacSearchTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
