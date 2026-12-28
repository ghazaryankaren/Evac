#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "EvacReviveTask.generated.h"

class AAIController;
class AActor;
class UStruct;

USTRUCT()
struct FEvacReviveTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AAIController> AIController = nullptr;

	/** The bot starts the revive within this share of its range, so the server never finds the bot out of range. */
	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float RangeShare = 0.6f;

	UPROPERTY()
	TObjectPtr<AActor> Fallen = nullptr;

	/** Time until the bot may retry a hold that did not start. */
	float RetryLeft = 0.f;
};

/** Sends the bot to a fallen teammate and holds the interact input there, just like a player reviving. */
USTRUCT(meta = (DisplayName = "Evac Lift Teammate", Category = "Evac|AI"))
struct FEvacReviveTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FEvacReviveTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
