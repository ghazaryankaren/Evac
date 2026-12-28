#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "EvacBTTask_Patrol.generated.h"

/** Runs FEvacPatrolState as a Behavior Tree task. Never finishes on its own: the tree's decorators abort it. */
UCLASS(meta = (DisplayName = "Evac Patrol"))
class UEvacBTTask_Patrol final : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UEvacBTTask_Patrol();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual uint16 GetInstanceMemorySize() const override;

protected:
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const float DeltaSeconds) override;
	virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const EBTNodeResult::Type TaskResult) override;
};
