#include "AI/EvacPatrolTask.h"

#include "StateTreeExecutionContext.h"

EStateTreeRunStatus FEvacPatrolTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	return Data.State.Start(Data.AIController) ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FEvacPatrolTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	return Data.State.Tick(Data.AIController, DeltaTime) ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
}

void FEvacPatrolTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FEvacPatrolState::Stop(Context.GetInstanceData(*this).AIController);
}
