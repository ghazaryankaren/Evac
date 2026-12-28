#include "AI/EvacBTTask_Search.h"

#include "AI/EvacAIAgent.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

UEvacBTTask_Search::UEvacBTTask_Search()
{
	NodeName = TEXT("Search");
	INIT_TASK_NODE_NOTIFY_FLAGS();
}

uint16 UEvacBTTask_Search::GetInstanceMemorySize() const
{
	return sizeof(FEvacSearchState);
}

FString UEvacBTTask_Search::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s: at the last known place, looks around %.1f s"), *Super::GetStaticDescription(), LookAroundTime);
}

EBTNodeResult::Type UEvacBTTask_Search::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	const bool bStarted = CastInstanceNodeMemory<FEvacSearchState>(NodeMemory)->Start(OwnerComp.GetAIOwner(), LookAroundTime);
	return bStarted ? EBTNodeResult::InProgress : EBTNodeResult::Failed;
}

void UEvacBTTask_Search::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const float DeltaSeconds)
{
	FEvacSearchState* Search = CastInstanceNodeMemory<FEvacSearchState>(NodeMemory);
	const TOptional<bool> Done = Search->Tick(OwnerComp.GetAIOwner(), TurnInterval, DeltaSeconds);
	if (Done.IsSet())
	{
		FinishLatentTask(OwnerComp, Done.GetValue() ? EBTNodeResult::Succeeded : EBTNodeResult::Failed);
	}
}

void UEvacBTTask_Search::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const EBTNodeResult::Type TaskResult)
{
	FEvacSearchState::Stop(OwnerComp.GetAIOwner());
	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}
