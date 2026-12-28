#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "EvacBTTask_Approach.generated.h"

/**
 * Follows the target while it is in sight, otherwise goes to where it was last seen. For a target in a vehicle, runs to the
 * nearest spot beside it. Stands still while a swing plays. Never finishes on its own: the tree's decorators abort it.
 */
UCLASS(meta = (DisplayName = "Evac Approach"))
class UEvacBTTask_Approach final : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UEvacBTTask_Approach();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const EBTMemoryInit::Type InitType) const override;
	virtual uint16 GetInstanceMemorySize() const override;

protected:
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const float DeltaSeconds) override;
	virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const EBTNodeResult::Type TaskResult) override;
};
