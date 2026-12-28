#include "AI/EvacSearchTask.h"

#include "StateTreeExecutionContext.h"

EStateTreeRunStatus FEvacSearchTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	return Data.State.Start(Data.AIController, Data.LookAroundTime) ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FEvacSearchTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const TOptional<bool> Done = Data.State.Tick(Data.AIController, Data.TurnInterval, DeltaTime);
	if (!Done.IsSet())
	{
		return EStateTreeRunStatus::Running;
	}
	return Done.GetValue() ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

void FEvacSearchTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FEvacSearchState::Stop(Context.GetInstanceData(*this).AIController);
}
