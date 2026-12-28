#include "AI/EvacBTTask_Patrol.h"

#include "AI/EvacAIAgent.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

UEvacBTTask_Patrol::UEvacBTTask_Patrol()
{
	NodeName = TEXT("Patrol");
	INIT_TASK_NODE_NOTIFY_FLAGS();
}

uint16 UEvacBTTask_Patrol::GetInstanceMemorySize() const
{
	return sizeof(FEvacPatrolState);
}

EBTNodeResult::Type UEvacBTTask_Patrol::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	const bool bStarted = CastInstanceNodeMemory<FEvacPatrolState>(NodeMemory)->Start(OwnerComp.GetAIOwner());
	return bStarted ? EBTNodeResult::InProgress : EBTNodeResult::Failed;
}

void UEvacBTTask_Patrol::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const float DeltaSeconds)
{
	if (!CastInstanceNodeMemory<FEvacPatrolState>(NodeMemory)->Tick(OwnerComp.GetAIOwner(), DeltaSeconds))
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
	}
}

void UEvacBTTask_Patrol::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const EBTNodeResult::Type TaskResult)
{
	FEvacPatrolState::Stop(OwnerComp.GetAIOwner());
	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}
