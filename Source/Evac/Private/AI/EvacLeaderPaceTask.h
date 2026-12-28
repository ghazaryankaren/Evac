#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "EvacLeaderPaceTask.generated.h"

class AAIController;
class UStruct;

USTRUCT()
struct FEvacLeaderPaceTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AAIController> AIController = nullptr;
};

/**
 * In a walk zone, makes the bot walk while its player walks, and run when they run, when they are far ahead or when it fights. A
 * global task, because walk zones matter in every state.
 */
USTRUCT(meta = (DisplayName = "Evac Keep Leader's Pace", Category = "Evac|AI"))
struct FEvacLeaderPaceTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FEvacLeaderPaceTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};
